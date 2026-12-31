/*
 * k568: configura o teclado Redragon Dark Avenger K568RGB-2 (ABNT2) no Linux.
 *
 * O teclado guarda a configuração na própria memória. Por isso o programa não
 * fica rodando: ele lê a configuração, muda o que você pediu, grava e termina.
 *
 *     argumentos --> comando (cmd_*) --> pacote de 1032 bytes --> /dev/hidrawN
 *                                          (enviar_bloco)          (teclado)
 *
 * Sugestão de leitura: comece pelo fim, em main(), e suba conforme as funções
 * forem aparecendo. Os bytes de cada pacote estão em docs/PROTOCOLO.md.
 */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <grp.h>
#include <linux/hidraw.h>
#include <pwd.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* ---------- constantes do protocolo ---------- */

#define TECLADO_ID "HID_ID=0003:0000258A:00000016"

#define TAM_PEDIDO 6     /* report 5: ID + 5 bytes, diz o que queremos ler */
#define TAM_BLOCO 1032   /* report 6: ID + 7 de cabeçalho + 1024 de dados */
#define TAM_DADOS 1024
#define INICIO_DADOS 8

/* Primeiro byte do cabeçalho. Somar 0x80 transforma gravação em leitura. */
enum { CMD_PERFIL = 0x03, CMD_TECLAS = 0x04, CMD_MACRO = 0x05,
       CMD_CORES = 0x08, CMD_LEDS = 0x09, LER = 0x80 };

/* Segundo byte: a página da memória do teclado. */
enum { PAG_TECLAS = 0xc8, PAG_CORES = 0xa8, PAG_LEDS = 0xac, PAG_MACRO = 0xcc };

/* Posições dentro dos dados do perfil: 8 bytes globais e depois o perfil 0. */
#define TAM_PERFIL 136
enum { P_JOGO = 8 + 4, P_EFEITO = 8 + 5, P_GRUPO = 8 + 6, P_EFEITOS = 8 + 0x12,
       P_MAGICO = 8 + 0x3e };
#define GRUPO_BASE 0x20

/* Posições dentro dos dados das teclas. Cada função ocupa 4 bytes. */
#define N_MATRIZ 132     /* 22 colunas x 6 linhas */
#define N_FN 48
enum { T_NORMAL = 0, T_FN_SOLTA = 0x210, T_FN_JUNTO = 0x2d0 };

#define N_MODOS 13
#define MODO_JOGO 14     /* 14º "efeito": uma cor para cada tecla */
#define COLORIDO 7       /* índice de cor que significa "várias cores" */
#define N_CORES 7
#define N_GRUPOS 5
#define N_MACROS 32
#define TAM_MACRO 128

/* ---------- tabelas ---------- */

struct tecla {
    const char *nome;
    uint8_t hid;         /* código USB que ela envia de fábrica */
    uint8_t matriz;      /* posição na tabela de funções */
    uint8_t led;         /* posição na tabela de cores */
    uint32_t fn;         /* função de fábrica com Fn (0 = nenhuma) */
};

/* Os nomes seguem o que está impresso no teclado ABNT2. */
static const struct tecla teclas[] = {
    {"esc",             0x29,   0,   0, 0x0e000005},
    {"f1",              0x3a,  12,   2, 0x04000183},
    {"f2",              0x3b,  18,   3, 0x040000ea},
    {"f3",              0x3c,  24,   4, 0x040000e9},
    {"f4",              0x3d,  30,   5, 0x040000e2},
    {"f5",              0x3e,  42,   7, 0x040000b6},
    {"f6",              0x3f,  48,   8, 0x040000b5},
    {"f7",              0x40,  54,   9, 0x040000cd},
    {"f8",              0x41,  60,  10, 0x040000b7},
    {"f9",              0x42,  66,  11, 0x0400018a},
    {"f10",             0x43,  72,  12, 0x04000223},
    {"f11",             0x44,  78,  13, 0x04000194},
    {"f12",             0x45,  84,  14, 0x04000192},
    {"printscreen",     0x46,  90,  15, 0x0b000000},
    {"scrolllock",      0x47,  96,  16, 0x00000000},
    {"pause",           0x48, 102,  17, 0x0e000007},
    {"apostrofo",       0x35,   1,  22, 0x00000000},
    {"1",               0x1e,   7,  23, 0x0b000020},
    {"2",               0x1f,  13,  24, 0x0b000021},
    {"3",               0x20,  19,  25, 0x0b000022},
    {"4",               0x21,  25,  26, 0x0b000023},
    {"5",               0x22,  31,  27, 0x0b000024},
    {"6",               0x23,  37,  28, 0x0b000025},
    {"7",               0x24,  43,  29, 0x0b000026},
    {"8",               0x25,  49,  30, 0x0b000027},
    {"9",               0x26,  55,  31, 0x0b000028},
    {"0",               0x27,  61,  32, 0x0b000029},
    {"menos",           0x2d,  67,  33, 0x00000000},
    {"igual",           0x2e,  73,  34, 0x00000000},
    {"backspace",       0x2a,  85,  36, 0x00000000},
    {"insert",          0x49,  91,  37, 0x0b000300},
    {"home",            0x4a,  97,  38, 0x0e000004},
    {"pageup",          0x4b, 103,  39, 0x00000000},
    {"tab",             0x2b,   2,  44, 0x00000000},
    {"q",               0x14,   8,  45, 0x00000000},
    {"w",               0x1a,  14,  46, 0x0e000000},
    {"e",               0x08,  20,  47, 0x00000000},
    {"r",               0x15,  26,  48, 0x00000000},
    {"t",               0x17,  32,  49, 0x00000000},
    {"y",               0x1c,  38,  50, 0x00000000},
    {"u",               0x18,  44,  51, 0x00000000},
    {"i",               0x0c,  50,  52, 0x00000000},
    {"o",               0x12,  56,  53, 0x00000000},
    {"p",               0x13,  62,  54, 0x00000000},
    {"acento",          0x2f,  68,  55, 0x00000000},
    {"abre_colchete",   0x30,  74,  56, 0x00000000},
    {"fecha_colchete",  0x31,  75,  78, 0x00000000},
    {"delete",          0x4c,  92,  59, 0x12000300},
    {"end",             0x4d,  98,  60, 0x0e000006},
    {"pagedown",        0x4e, 104,  61, 0x00000000},
    {"capslock",        0x39,   3,  66, 0x00000000},
    {"a",               0x04,   9,  67, 0x00000000},
    {"s",               0x16,  15,  68, 0x00000000},
    {"d",               0x07,  21,  69, 0x00000000},
    {"f",               0x09,  27,  70, 0x00000000},
    {"g",               0x0a,  33,  71, 0x00000000},
    {"h",               0x0b,  39,  72, 0x00000000},
    {"j",               0x0d,  45,  73, 0x00000000},
    {"k",               0x0e,  51,  74, 0x00000000},
    {"l",               0x0f,  57,  75, 0x00000000},
    {"cedilha",         0x33,  63,  76, 0x00000000},
    {"til",             0x34,  69,  77, 0x00000000},
    {"enter",           0x28,  81,  79, 0x00000000},
    {"shift",           0xe1,   4,  88, 0x00000000},
    {"z",               0x1d,  10,  90, 0x00000000},
    {"x",               0x1b,  16,  91, 0x00000000},
    {"c",               0x06,  22,  92, 0x00000000},
    {"v",               0x19,  28,  93, 0x00000000},
    {"b",               0x05,  34,  94, 0x00000000},
    {"n",               0x11,  40,  95, 0x00000000},
    {"m",               0x10,  46,  96, 0x00000000},
    {"virgula",         0x36,  52,  97, 0x00000000},
    {"ponto",           0x37,  58,  98, 0x00000000},
    {"ponto_virgula",   0x38,  64,  99, 0x00000000},
    {"shift_dir",       0xe5,  82, 102, 0x00000000},
    {"cima",            0x52, 100, 104, 0x0c000100},
    {"ctrl",            0xe0,   5, 110, 0x00000000},
    {"super",           0xe3,  11, 111, 0x0e000001},
    {"alt",             0xe2,  17, 112, 0x00000000},
    {"espaco",          0x2c,  35, 115, 0x00000000},
    {"altgr",           0xe6,  53, 118, 0x00000000},
    {"fn",              0x00,  59, 119, 0x00000000},
    {"menu",            0x65,  65, 120, 0x00000000},
    {"ctrl_dir",        0xe4,  77, 122, 0x00000000},
    {"esquerda",        0x50,  95, 125, 0x0d000200},
    {"baixo",           0x51, 101, 126, 0x0c000200},
    {"direita",         0x4f, 107, 127, 0x0d000100},
    {"barra_invertida", 0x64,  88,  89, 0x00000000},
    {"barra",           0x87,  70, 100, 0x00000000},
};
#define N_TECLAS (sizeof teclas / sizeof *teclas)

/* Códigos que não têm tecla própria, mas podem ser usados numa ação. */
static const struct { const char *nome; uint8_t hid; } extras[] = {
    {"numlock", 0x53}, {"kp/", 0x54}, {"kp*", 0x55}, {"kp-", 0x56},
    {"kpmais", 0x57}, {"kpenter", 0x58}, {"kp1", 0x59}, {"kp2", 0x5a},
    {"kp3", 0x5b}, {"kp4", 0x5c}, {"kp5", 0x5d}, {"kp6", 0x5e},
    {"kp7", 0x5f}, {"kp8", 0x60}, {"kp9", 0x61}, {"kp0", 0x62},
    {"kp.", 0x63}, {"super_dir", 0xe7},
    {"f13", 0x68}, {"f14", 0x69}, {"f15", 0x6a}, {"f16", 0x6b},
    {"f17", 0x6c}, {"f18", 0x6d}, {"f19", 0x6e}, {"f20", 0x6f},
    {"f21", 0x70}, {"f22", 0x71}, {"f23", 0x72}, {"f24", 0x73},
};

/* Teclas de mídia: códigos da página "Consumer" do padrão USB HID. */
static const struct { const char *nome; uint16_t codigo; } midias[] = {
    {"play", 0x0cd}, {"parar", 0x0b7}, {"anterior", 0x0b6}, {"proxima", 0x0b5},
    {"vol+", 0x0e9}, {"vol-", 0x0ea}, {"mudo", 0x0e2}, {"player", 0x183},
    {"email", 0x18a}, {"calculadora", 0x192}, {"arquivos", 0x194},
    {"busca", 0x221}, {"navegador", 0x223}, {"voltar", 0x224},
    {"avancar", 0x225}, {"parar_pagina", 0x226}, {"atualizar", 0x227},
    {"favoritos", 0x22a},
};
#define N_MIDIAS (sizeof midias / sizeof *midias)

/* Efeitos, na ordem em que o teclado os numera a partir de 1. */
static const struct {
    const char *nome, *original;
    bool velocidade, brilho, cor;
} modos[N_MODOS] = {
    {"cobra", "Retro snake", true, true, true},
    {"neon", "Neon stream", true, false, false},
    {"reacao", "Reaction", true, true, true},
    {"onda", "Sine wave", true, true, true},
    {"fixo", "Fixed on", false, true, true},
    {"respirar", "Respire", true, false, true},
    {"arcoiris", "Rainbow", true, false, false},
    {"relampago", "Flash away", true, true, true},
    {"chuva", "Raindrops", true, true, true},
    {"roda", "Rainbow wheel", true, false, false},
    {"ondulacao", "Ripples shining", true, true, true},
    {"estrelas", "Stars twinkle", true, true, false},
    {"sombra", "Shadow disappear", true, true, true},
};

/* Teclas acesas de fábrica em cada grupo do modo jogo (Fn+1 a Fn+5). */
static const char *const grupos_fabrica[N_GRUPOS] = {
    "esc w a s d cima esquerda direita baixo",
    "f1 f2 f3 1 2 3 4 5 tab q w e r a s d g shift b ctrl alt espaco "
    "printscreen pageup pagedown home end",
    "1 2 3 4 5 6 7 q w e r t a s d f g shift c v ctrl",
    "1 2 3 4 5 6 7 q w e r a s d f",
    "w r a s d shift ctrl alt cima esquerda direita baixo",
};

/* ---------- estado local ---------- */

/*
 * Cores e macros são gravadas em blocos que o programa original nunca lê de
 * volta. Para mudar um item sem apagar os vizinhos, guardamos uma cópia do que
 * foi gravado, assim como ele faz.
 *
 * Só há uint8_t aqui, então a struct não tem espaços vazios entre os campos e
 * pode ser salva em arquivo diretamente.
 */
struct estado {
    uint8_t magico[8];
    uint8_t cores[N_MODOS][N_CORES][3];       /* R, G, B */
    uint8_t leds[N_GRUPOS + 1][N_MATRIZ][3];  /* R, G, B; o 6º grupo é sobra */
    uint8_t macros[N_MACROS][TAM_MACRO];
    uint8_t gravou_cores;                     /* 1 = "cores" está no teclado */
    uint8_t gravou_leds[(N_GRUPOS + 1) / 2];  /* o mesmo, por par de grupos */
};
#define MAGICO_ESTADO "K568EST1"
#define MAGICO_BACKUP "K568BKP1"

#define SEM_PERMISSAO 2  /* código de saída; a interface gráfica depende dele */

static bool simular;     /* --simular: mostra os pacotes em vez de gravar */

/* ---------- utilidades ---------- */

/* Mostra o erro e termina. Num programa de linha de comando que faz uma coisa
 * por vez, sair logo é mais simples do que propagar o erro por cada função. */
__attribute__((noreturn, format(printf, 1, 2)))
static void erro(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("k568: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

static void dormir_ms(long ms)
{
    struct timespec t = {ms / 1000, ms % 1000 * 1000000};
    nanosleep(&t, NULL);
}

/* Lê um inteiro e confere o intervalo. Recusa sobras, como em "3x". */
static long numero(const char *s, long min, long max, const char *oque)
{
    char *fim;
    errno = 0;
    long v = strtol(s, &fim, 10);
    if (fim == s || *fim || errno || v < min || v > max)
        erro("%s deve ser um número de %ld a %ld, e não \"%s\"", oque, min, max, s);
    return v;
}

/*
 * Converte "ff8000" em três bytes. strtoul() com base 16 devolve 0xff8000; o
 * deslocamento (>>) traz cada par de dígitos para o fim do número, e guardar
 * num uint8_t descarta o resto.
 */
static void ler_cor(const char *s, uint8_t rgb[3])
{
    if (*s == '#')
        s++;
    if (strlen(s) != 6 || strspn(s, "0123456789abcdefABCDEF") != 6)
        erro("cor inválida: \"%s\" (use RRGGBB, como ff8000)", s);
    unsigned long v = strtoul(s, NULL, 16);
    rgb[0] = v >> 16;
    rgb[1] = v >> 8;
    rgb[2] = v;
}

static const struct tecla *achar_tecla(const char *nome)
{
    for (size_t i = 0; i < N_TECLAS; i++)
        if (!strcasecmp(nome, teclas[i].nome))
            return &teclas[i];
    return NULL;
}

/* O mesmo, mas uma tecla que não existe encerra o programa. */
static const struct tecla *exigir_tecla(const char *nome)
{
    const struct tecla *t = achar_tecla(nome);
    if (!t)
        erro("tecla desconhecida: \"%s\" (veja \"k568 nomes\")", nome);
    return t;
}

/* Código USB de um nome de tecla, ou 0 se não existir. */
static uint8_t achar_hid(const char *nome)
{
    const struct tecla *t = achar_tecla(nome);
    if (t)
        return t->hid;
    for (size_t i = 0; i < sizeof extras / sizeof *extras; i++)
        if (!strcasecmp(nome, extras[i].nome))
            return extras[i].hid;
    return 0;
}

/* O caminho inverso de achar_hid(). */
static const char *nome_hid(uint8_t hid)
{
    for (size_t i = 0; i < N_TECLAS; i++)
        if (hid && teclas[i].hid == hid)
            return teclas[i].nome;
    for (size_t i = 0; i < sizeof extras / sizeof *extras; i++)
        if (extras[i].hid == hid)
            return extras[i].nome;
    return "?";
}

/* ---------- conversa com o teclado ---------- */

/*
 * "Feature report" é um bloco de configuração do padrão HID, separado das
 * teclas digitadas. No Linux ele é trocado por ioctl() em /dev/hidrawN.
 *
 * São ponteiros de função para que os testes usem um teclado falso.
 */
static int fd_teclado = -1;

static int hid_enviar(uint8_t *buf, size_t tam)
{
    return ioctl(fd_teclado, HIDIOCSFEATURE(tam), buf);
}

static int hid_receber(uint8_t *buf, size_t tam)
{
    return ioctl(fd_teclado, HIDIOCGFEATURE(tam), buf);
}

static int (*enviar)(uint8_t *, size_t) = hid_enviar;
static int (*receber)(uint8_t *, size_t) = hid_receber;

/*
 * Só abrir o teclado exige root. Logo depois, voltamos a ser quem chamou o sudo
 * ou o pkexec: assim, os arquivos ficam com o dono certo e um defeito no resto
 * do programa não tem poder de root. A ordem importa: sem ser root, não dá
 * mais para trocar os grupos.
 */
static void largar_root(void)
{
    const char *u = getenv("PKEXEC_UID");
    if (!u)
        u = getenv("SUDO_UID");
    if (geteuid() != 0 || !u)
        return;
    struct passwd *p = getpwuid((uid_t)strtoul(u, NULL, 10));
    if (!p || initgroups(p->pw_name, p->pw_gid) ||
        setresgid(p->pw_gid, p->pw_gid, p->pw_gid) ||
        setresuid(p->pw_uid, p->pw_uid, p->pw_uid))
        erro("não consegui largar a permissão de root");
}

/*
 * Acha a interface de configuração. O teclado cria dois hidraw com o mesmo ID;
 * o certo é o que descreve um feature report de 0x0407 bytes.
 */
static void abrir_teclado(void)
{
    static const uint8_t marca[] = {0x96, 0x07, 0x04, 0xb1, 0x02};
    glob_t g;
    char dev[64] = "";
    int achados = 0;

    if (!glob("/sys/class/hidraw/hidraw*", 0, NULL, &g)) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            char cam[512], buf[4096];
            FILE *f;
            size_t n;

            snprintf(cam, sizeof cam, "%s/device/uevent", g.gl_pathv[i]);
            if (!(f = fopen(cam, "r")))
                continue;
            n = fread(buf, 1, sizeof buf - 1, f);
            fclose(f);
            buf[n] = '\0';
            if (!strstr(buf, TECLADO_ID))
                continue;

            snprintf(cam, sizeof cam, "%s/device/report_descriptor", g.gl_pathv[i]);
            if (!(f = fopen(cam, "rb")))
                continue;
            n = fread(buf, 1, sizeof buf, f);
            fclose(f);
            if (memmem(buf, n, marca, sizeof marca)) {
                snprintf(dev, sizeof dev, "/dev/%s", strrchr(g.gl_pathv[i], '/') + 1);
                achados++;
            }
        }
        globfree(&g);
    }
    if (!achados)
        erro("teclado não encontrado (USB 258a:0016)");
    if (achados > 1)
        erro("há mais de um teclado compatível; deixe só um conectado");
    fd_teclado = open(dev, O_RDWR | O_CLOEXEC);
    if (fd_teclado < 0 && errno == EACCES) {
        fprintf(stderr, "k568: sem permissão para abrir %s (use sudo)\n", dev);
        exit(SEM_PERMISSAO);
    }
    if (fd_teclado < 0)
        erro("não consegui abrir %s: %s", dev, strerror(errno));
    largar_root();
}

/* O programa original tenta até 3 vezes, com 100 ms entre elas. */
static bool tentar(int (*f)(uint8_t *, size_t), uint8_t *buf, size_t tam)
{
    for (int i = 0; i < 3; i++) {
        if (i)
            dormir_ms(100);
        if (f(buf, tam) >= 0)
            return true;
    }
    return false;
}

/* Pede um bloco com o report 5 e o recebe pelo report 6. */
static void ler_bloco(uint8_t cmd, uint8_t pagina, uint8_t dados[TAM_DADOS])
{
    uint8_t pedido[TAM_PEDIDO] = {5, cmd | LER, pagina};
    uint8_t bloco[TAM_BLOCO] = {6};
    bool vazio = true;

    if (!tentar(enviar, pedido, sizeof pedido))
        erro("falha ao pedir a configuração: %s", strerror(errno));
    dormir_ms(10);
    if (!tentar(receber, bloco, sizeof bloco))
        erro("falha ao ler a configuração: %s", strerror(errno));

    for (int i = INICIO_DADOS; i < TAM_BLOCO; i++)
        vazio = vazio && !bloco[i];
    /* Sem esta checagem, uma leitura ruim seria gravada de volta. */
    if (bloco[1] != (cmd | LER) || vazio)
        erro("resposta inesperada do teclado (%02x %02x); nada foi alterado",
             bloco[0], bloco[1]);
    memcpy(dados, bloco + INICIO_DADOS, TAM_DADOS);
}

/* Grava um bloco. O 4º byte (0x40) vale para tudo, menos para o perfil. */
static void enviar_bloco(uint8_t cmd, uint8_t pagina, const uint8_t *dados,
                         size_t tam)
{
    uint8_t bloco[TAM_BLOCO] = {6, cmd, pagina, 0,
                                cmd == CMD_PERFIL ? 0 : 0x40};
    memcpy(bloco + INICIO_DADOS, dados, tam);

    if (simular) {
        printf("report 6, comando %02x, página %02x:\n", cmd, pagina);
        for (size_t i = 0; i < INICIO_DADOS + tam; i++)
            printf("%02x%c", bloco[i], i % 32 == 31 ? '\n' : ' ');
        putchar('\n');
        return;
    }
    if (!tentar(enviar, bloco, sizeof bloco))
        erro("falha ao gravar: %s", strerror(errno));
    dormir_ms(40);       /* tempo para o teclado gravar na memória */
}

/* Grava e lê de volta: só dá certo se o teclado devolver o que mandamos. As
 * cores e as macros não têm essa conferência, porque não sabemos lê-las. */
static void gravar_perfil(const uint8_t *perfil)
{
    uint8_t lido[TAM_DADOS];
    enviar_bloco(CMD_PERFIL, 0, perfil, TAM_PERFIL);
    if (simular)
        return;
    dormir_ms(50);
    ler_bloco(CMD_PERFIL, 0, lido);
    if (memcmp(lido, perfil, TAM_PERFIL))
        erro("o teclado não confirmou a iluminação gravada");
}

static void gravar_teclas(const uint8_t *mapa)
{
    uint8_t lido[TAM_DADOS];
    enviar_bloco(CMD_TECLAS, PAG_TECLAS, mapa, TAM_DADOS);
    if (simular)
        return;
    dormir_ms(50);
    ler_bloco(CMD_TECLAS, PAG_TECLAS, lido);
    if (memcmp(lido, mapa, T_FN_JUNTO + N_FN * 4))
        erro("o teclado não confirmou as teclas gravadas");
}

/* ---------- arquivos ---------- */

/* Caminho de um arquivo em ~/.local/state/k568. A pasta vem do cadastro do
 * usuário, porque com sudo a variável HOME seria a do root. */
static void caminho_estado(char *cam, size_t tam, const char *arquivo)
{
    static const char *const partes[] = {"/.local", "/state", "/k568"};
    const char *raiz = getenv("K568_ESTADO");    /* usado pelos testes */
    if (raiz) {
        snprintf(cam, tam, "%s/%s", raiz, arquivo);
        return;
    }
    struct passwd *p = getpwuid(getuid());
    if (!p)
        erro("usuário não encontrado");
    char dir[512];
    snprintf(dir, sizeof dir, "%s", p->pw_dir);
    for (int i = 0; i < 3; i++) {
        size_t n = strlen(dir);
        snprintf(dir + n, sizeof dir - n, "%s", partes[i]);
        mkdir(dir, 0755);            /* se falhar, o erro aparece ao salvar */
    }
    snprintf(cam, tam, "%s/%s", dir, arquivo);
}

/* Grava num arquivo temporário e só então troca o nome. Assim, uma queda de
 * energia no meio não deixa o arquivo pela metade. */
static void salvar_arquivo(const char *cam, const void *dados, size_t tam)
{
    char tmp[620];
    snprintf(tmp, sizeof tmp, "%s.XXXXXX", cam);
    int fd = mkstemp(tmp);
    if (fd < 0)
        erro("não consegui criar %s: %s", cam, strerror(errno));
    bool ok = write(fd, dados, tam) == (ssize_t)tam && !fchmod(fd, 0644) &&
              !fsync(fd);
    ok = !close(fd) && ok;
    if (!ok || rename(tmp, cam)) {
        unlink(tmp);
        erro("não consegui salvar %s", cam);
    }
}

/* As cores de fábrica, usadas enquanto não há nada gravado por nós. */
static void estado_inicial(struct estado *e)
{
    static const uint8_t padrao[N_CORES][3] = {
        {255, 0, 0}, {0, 0, 255}, {0, 255, 0}, {255, 255, 0},
        {255, 0, 255}, {0, 255, 255}, {255, 255, 255}};

    memset(e, 0, sizeof *e);
    memcpy(e->magico, MAGICO_ESTADO, 8);
    for (int m = 0; m < N_MODOS; m++)
        memcpy(e->cores[m], padrao, sizeof padrao);
    for (int g = 0; g < N_GRUPOS; g++) {
        char lista[256], *p = lista, *nome;
        snprintf(lista, sizeof lista, "%s", grupos_fabrica[g]);
        while ((nome = strsep(&p, " ")))
            e->leds[g][exigir_tecla(nome)->led][0] = 255;
    }
}

static void carregar_estado(struct estado *e)
{
    char cam[600];
    caminho_estado(cam, sizeof cam, "estado.bin");
    FILE *f = fopen(cam, "rb");
    if (!f) {
        if (errno != ENOENT)
            erro("não consegui ler %s: %s", cam, strerror(errno));
        estado_inicial(e);
        return;
    }
    bool ok = fread(e, sizeof *e, 1, f) == 1 && !memcmp(e->magico, MAGICO_ESTADO, 8);
    fclose(f);
    if (!ok)
        erro("%s está corrompido; renomeie-o para recomeçar", cam);
}

static void salvar_estado(const struct estado *e)
{
    char cam[600];
    if (simular)
        return;
    caminho_estado(cam, sizeof cam, "estado.bin");
    salvar_arquivo(cam, e, sizeof *e);
}

/* Só o que dá para ler do teclado; cores e macros ficam de fora. O "mágico" no
 * começo do arquivo permite recusar um arquivo que não seja backup. */
struct backup {
    uint8_t magico[8];
    uint8_t perfil[TAM_DADOS];
    uint8_t teclas[TAM_DADOS];
};

static void salvar_backup(const char *cam)
{
    struct backup b;
    memcpy(b.magico, MAGICO_BACKUP, 8);
    ler_bloco(CMD_PERFIL, 0, b.perfil);
    ler_bloco(CMD_TECLAS, PAG_TECLAS, b.teclas);
    salvar_arquivo(cam, &b, sizeof b);
}

/* Antes da primeira gravação, guarda a configuração como ela estava. */
static void garantir_original(void)
{
    char cam[600];
    if (simular)
        return;
    caminho_estado(cam, sizeof cam, "original.bin");
    if (access(cam, F_OK) == 0)
        return;
    salvar_backup(cam);
    printf("Configuração original salva em %s\n", cam);
}

/* ---------- ações das teclas ---------- */

/* O teclado espera o byte mais significativo primeiro. */
static void por_codigo(uint8_t *p, uint32_t v)
{
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >> 8;
    p[3] = v;
}

/*
 * Separa "ctrl+shift+c" em modificadores e tecla.
 *
 * Os códigos USB dos modificadores vão de 0xe0 a 0xe7 e, no byte de
 * modificadores, cada um é um bit na mesma ordem: 0xe0 é o bit 0, etc.
 * Se todos forem modificadores, "hid" fica 0.
 */
static bool ler_combinacao(const char *texto, uint8_t *mods, uint8_t *hid)
{
    char copia[128], *p = copia, *parte;
    if (strlen(texto) >= sizeof copia)
        return false;
    strcpy(copia, texto);
    *mods = *hid = 0;
    while ((parte = strsep(&p, "+"))) {
        uint8_t h = achar_hid(parte);
        if (h >= 0xe0 && h <= 0xe7)
            *mods |= 1 << (h - 0xe0);
        else if (!h || *hid)
            return false;
        else
            *hid = h;
    }
    return true;
}

/*
 * Transforma o texto de uma ação nos 4 bytes que o teclado guarda:
 *   00 00 MM KK   tecla KK com os modificadores MM
 *   06 00 00 KK   um modificador sozinho
 *   04 00 CC CC   tecla de mídia
 *   10 00 RR NN   macro NN (a partir de 0), com o modo de repetição RR
 *   00 00 00 00   desativada
 */
static void ler_acao(const char *texto, uint8_t cod[4])
{
    uint8_t mods, hid;

    if (!strcasecmp(texto, "nada")) {
        por_codigo(cod, 0);
        return;
    }
    if (!strncasecmp(texto, "macro:", 6)) {
        char num[16];
        uint8_t modo = 1;
        const char *resto = strchr(texto + 6, ':');
        size_t n = resto ? (size_t)(resto - texto - 6) : strlen(texto + 6);
        if (n >= sizeof num)
            erro("ação inválida: \"%s\"", texto);
        memcpy(num, texto + 6, n);
        num[n] = '\0';
        if (resto) {
            if (!strcasecmp(resto, ":segurar"))
                modo = 4;
            else if (!strcasecmp(resto, ":alternar"))
                modo = 5;
            else
                erro("repetição desconhecida: \"%s\" (use segurar ou alternar)",
                     resto + 1);
        }
        por_codigo(cod, 0x10000000u | modo << 8 |
                        (numero(num, 1, N_MACROS, "a macro") - 1));
        return;
    }
    for (size_t i = 0; i < N_MIDIAS; i++)
        if (!strcasecmp(texto, midias[i].nome)) {
            por_codigo(cod, 0x04000000u | midias[i].codigo);
            return;
        }
    if (!strcasecmp(texto, "fn"))
        erro("a tecla Fn não pode ser movida para outro lugar");
    if (!ler_combinacao(texto, &mods, &hid))
        erro("ação desconhecida: \"%s\" (veja \"k568 nomes\")", texto);
    if (!hid && !(mods & (mods - 1)))        /* só um bit ligado */
        por_codigo(cod, 0x060000e0u + (uint32_t)__builtin_ctz(mods));
    else
        por_codigo(cod, (uint32_t)mods << 8 | hid);
}

/* O inverso: descreve os 4 bytes para uma pessoa. */
static void descrever(const uint8_t c[4], char *s, size_t tam)
{
    uint16_t v = c[2] << 8 | c[3];
    size_t n = 0;

    if (!(c[0] | c[1] | c[2] | c[3])) {
        snprintf(s, tam, "nada");
    } else if (c[0] == 0 && c[1] == 0) {
        s[0] = '\0';
        for (int i = 0; i < 8; i++)
            if (c[2] >> i & 1)
                n += snprintf(s + n, tam - n, "%s+", nome_hid(0xe0 + i));
        if (c[3])
            snprintf(s + n, tam - n, "%s", nome_hid(c[3]));
        else
            s[n - 1] = '\0';                 /* tira o "+" do fim */
    } else if (c[0] == 6) {
        snprintf(s, tam, "%s", nome_hid(c[3]));
    } else if (c[0] == 0x20) {
        snprintf(s, tam, "fn");
    } else if (c[0] == 0x10) {
        snprintf(s, tam, "macro:%d%s", c[3] + 1,
                 c[2] == 4 ? ":segurar" : c[2] == 5 ? ":alternar" : "");
    } else {
        snprintf(s, tam, "função interna %02x%02x%02x%02x", c[0], c[1], c[2], c[3]);
        for (size_t i = 0; c[0] == 4 && i < N_MIDIAS; i++)
            if (midias[i].codigo == v)
                snprintf(s, tam, "%s", midias[i].nome);
    }
}

/*
 * Onde fica a função de uma tecla. Se ela tem uma função com Fn, a tabela
 * principal guarda só "02 00 00 NN", e NN aponta para as duas tabelas de Fn.
 * Devolve NULL se pedirem a função com Fn de uma tecla que não tem.
 */
static uint8_t *lugar_da_tecla(uint8_t *mapa, const struct tecla *t, bool com_fn)
{
    uint8_t *p = mapa + T_NORMAL + t->matriz * 4;
    if (p[0] != 2)
        return com_fn ? NULL : p;
    if (p[3] >= N_FN)
        erro("índice de Fn inválido na tecla %s", t->nome);
    return mapa + (com_fn ? T_FN_JUNTO : T_FN_SOLTA) + p[3] * 4;
}

/* ---------- macros ---------- */

/*
 * Acrescenta um evento: a tecla desceu ou subiu, e quanto esperar depois.
 *
 *   espera até 127 ms:  [desceu | ms] [tecla]
 *   espera maior:       [desceu | resto] [tecla] 00 03 [centenas, 2 bytes]
 *
 * "desceu" é o bit 0x80. O menor tempo aceito é 3 ms.
 */
static size_t evento(uint8_t *m, size_t n, bool desceu, uint8_t hid, long ms)
{
    uint8_t bit = desceu ? 0x80 : 0;
    if (n + (ms > 127 ? 6 : 2) > TAM_MACRO)
        erro("macro grande demais: cabem %d bytes", TAM_MACRO);
    if (ms <= 127) {
        m[n++] = bit | (ms < 3 ? 3 : ms);
        m[n++] = hid;
    } else {
        long resto = ms % 100, centenas = ms / 100;
        m[n++] = bit | (resto < 3 ? 3 : resto);
        m[n++] = hid;
        m[n++] = 0;
        m[n++] = 3;
        m[n++] = centenas >> 8;
        m[n++] = centenas;
    }
    return n;
}

/*
 * Compila uma lista de passos:
 *   a, ctrl+c   aperta e solta
 *   :a  /a      só aperta / só solta
 *   200ms       espera depois do passo anterior
 */
static void compilar_macro(uint8_t m[TAM_MACRO], long vezes, int n, char **passos)
{
    struct { bool desceu; uint8_t hid; long ms; } ev[TAM_MACRO];
    int ne = 0;
    bool apertada[256] = {false};
    size_t tam = 2;

    for (int i = 0; i < n; i++) {
        const char *s = passos[i];
        size_t len = strlen(s);
        uint8_t mods, hid;

        if (len > 2 && s[0] >= '0' && s[0] <= '9' && !strcmp(s + len - 2, "ms")) {
            char num[16];
            if (!ne)
                erro("a macro não pode começar com uma espera");
            snprintf(num, sizeof num, "%.*s", (int)(len - 2), s);
            ev[ne - 1].ms = numero(num, 3, 60000, "a espera em ms");
            continue;
        }
        bool so_aperta = *s == ':', so_solta = *s == '/';
        if (!ler_combinacao(s + (so_aperta || so_solta), &mods, &hid))
            erro("passo inválido na macro: \"%s\"", s);

        /* Aperta os modificadores e a tecla; depois solta na ordem inversa. */
        uint8_t ordem[9];
        int k = 0;
        for (int b = 0; b < 8; b++)
            if (mods >> b & 1)
                ordem[k++] = 0xe0 + b;
        if (hid)
            ordem[k++] = hid;
        if (ne + 2 * k > TAM_MACRO)
            erro("macro grande demais");
        for (int j = 0; !so_solta && j < k; j++) {
            ev[ne].desceu = true;
            ev[ne].hid = ordem[j];
            ev[ne++].ms = 10;
            apertada[ordem[j]] = true;
        }
        for (int j = k - 1; !so_aperta && j >= 0; j--) {
            ev[ne].desceu = false;
            ev[ne].hid = ordem[j];
            ev[ne++].ms = 10;
            apertada[ordem[j]] = false;
        }
    }
    for (int i = 0; i < 256; i++)
        if (apertada[i])
            erro("a macro termina com \"%s\" apertada; acrescente /%s",
                 nome_hid(i), nome_hid(i));

    memset(m, 0, TAM_MACRO);
    m[0] = vezes >> 8;
    m[1] = vezes;
    for (int i = 0; i < ne; i++)
        tam = evento(m, tam, ev[i].desceu, ev[i].hid, ev[i].ms);
}

/* ---------- montagem dos blocos de cor ---------- */

/* 7 cores para cada efeito, em B, G, R. O efeito 0 não existe e fica zerado. */
static void montar_cores(const struct estado *e, uint8_t d[TAM_DADOS])
{
    memset(d, 0, TAM_DADOS);
    for (int m = 0; m < N_MODOS; m++)
        for (int c = 0; c < N_CORES; c++)
            for (int k = 0; k < 3; k++)
                d[(m + 1) * N_CORES * 3 + c * 3 + k] = e->cores[m][c][2 - k];
}

/* Dois grupos por bloco. Cada grupo traz todos os B, todos os G e todos os R. */
static void montar_leds(const struct estado *e, int par, uint8_t d[TAM_DADOS])
{
    memset(d, 0, TAM_DADOS);
    for (int g = 0; g < 2; g++)
        for (int i = 0; i < N_MATRIZ; i++)
            for (int k = 0; k < 3; k++)
                d[(g * 3 + k) * N_MATRIZ + i] = e->leds[par * 2 + g][i][2 - k];
}

/* Apaga as luzes antes de trocar as tabelas de cor, como o programa original. */
static void apagar_luzes(const uint8_t *perfil)
{
    uint8_t p[TAM_PERFIL];
    memcpy(p, perfil, sizeof p);
    p[P_EFEITO] = 0;
    p[P_GRUPO] = 0;
    enviar_bloco(CMD_PERFIL, 0, p, sizeof p);
    if (!simular)
        dormir_ms(50);
}

/* Lê o perfil e o prepara para ser alterado. */
static void preparar_perfil(uint8_t p[TAM_DADOS])
{
    ler_bloco(CMD_PERFIL, 0, p);
    p[0] = 0;                        /* perfil ativo: o único que usamos */
    p[P_MAGICO] = 0x5a;              /* marca de "perfil válido" */
    p[P_MAGICO + 1] = 0xa5;
}

/* ---------- comandos ---------- */

/*
 * Todas as funções cmd_* têm os mesmos parâmetros, para caberem na tabela
 * "comandos" no fim do arquivo: a quantidade de argumentos e a lista deles.
 */
static void cmd_info(int n, char **a)
{
    uint8_t p[TAM_DADOS];
    (void)n, (void)a;
    ler_bloco(CMD_PERFIL, 0, p);
    if (p[P_JOGO])
        printf("Luz: modo jogo, grupo %d\n", p[P_GRUPO] - GRUPO_BASE + 1);
    else if (!p[P_EFEITO])
        printf("Luz: desligada\n");
    else if (p[P_EFEITO] <= N_MODOS)
        printf("Luz: %s\n", modos[p[P_EFEITO] - 1].nome);
    else
        printf("Luz: efeito desconhecido (%d)\n", p[P_EFEITO]);

    printf("\n%-11s %-10s %-7s %s\n", "modo", "velocidade", "brilho", "cor");
    for (int m = 0; m < N_MODOS; m++) {
        const uint8_t *q = p + P_EFEITOS + m * 2;
        char v[8] = "-", b[8] = "-", c[16] = "-";
        if (modos[m].velocidade)
            snprintf(v, sizeof v, "%d", (q[1] >> 4) + 1);
        if (modos[m].brilho)
            snprintf(b, sizeof b, "%d", (q[1] & 15) + 1);
        if (modos[m].cor && (q[0] & 15) == COLORIDO)
            strcpy(c, "colorido");
        else if (modos[m].cor)
            snprintf(c, sizeof c, "cor %d", (q[0] & 15) + 1);
        printf("%-11s %-10s %-7s %s\n", modos[m].nome, v, b, c);
    }
}

/*
 * O mesmo que "info", para outros programas (a interface gráfica).
 * Cor vazia quer dizer desconhecida: o teclado não conta suas cores, então só
 * sabemos as que este programa gravou. "conhecido" diz isso de cada grupo; sem
 * ele, as cores do grupo são só as de fábrica.
 */
static void cmd_json(int n, char **a)
{
    uint8_t p[TAM_DADOS];
    struct estado e;
    (void)n, (void)a;
    ler_bloco(CMD_PERFIL, 0, p);
    carregar_estado(&e);

    int g = p[P_GRUPO] - GRUPO_BASE;
    const char *modo = p[P_JOGO] ? "jogo" : "desligada";
    if (!p[P_JOGO] && p[P_EFEITO] >= 1 && p[P_EFEITO] <= N_MODOS)
        modo = modos[p[P_EFEITO] - 1].nome;
    printf("{\"modo\":\"%s\",\"grupo\":%d,\"efeitos\":[", modo,
           g >= 0 && g < N_GRUPOS ? g + 1 : 1);
    for (int m = 0; m < N_MODOS; m++) {
        const uint8_t *q = p + P_EFEITOS + m * 2;
        int c = q[0] & 15;
        char cor[8] = "";
        if (e.gravou_cores && c < N_CORES)
            snprintf(cor, sizeof cor, "%02x%02x%02x", e.cores[m][c][0],
                     e.cores[m][c][1], e.cores[m][c][2]);
        /* 0 em velocidade ou brilho: o efeito não tem esse ajuste. */
        printf("%s{\"nome\":\"%s\",\"velocidade\":%d,\"brilho\":%d,"
               "\"tem_cor\":%s,\"colorido\":%s,\"cor\":\"%s\"}",
               m ? "," : "", modos[m].nome,
               modos[m].velocidade ? (q[1] >> 4) + 1 : 0,
               modos[m].brilho ? (q[1] & 15) + 1 : 0,
               modos[m].cor ? "true" : "false",
               c == COLORIDO ? "true" : "false", cor);
    }
    printf("],\"grupos\":[");
    for (g = 0; g < N_GRUPOS; g++) {
        printf("%s{\"conhecido\":%s,\"cores\":{", g ? "," : "",
               e.gravou_leds[g / 2] ? "true" : "false");
        for (size_t t = 0; t < N_TECLAS; t++) {
            const uint8_t *c = e.leds[g][teclas[t].led];
            printf("%s\"%s\":\"%02x%02x%02x\"", t ? "," : "", teclas[t].nome,
                   c[0], c[1], c[2]);
        }
        printf("}}");
    }
    printf("]}\n");
}

/*
 * Muda o efeito. Só os campos pedidos são alterados: o resto do perfil volta ao
 * teclado como foi lido. Dois ajustes dividem cada byte, 4 bits para cada um:
 * "& 0x0f" preserva a metade baixa e "<< 4" leva o valor novo para a alta.
 */
static void cmd_luz(int n, char **a)
{
    uint8_t p[TAM_DADOS], d[TAM_DADOS];
    struct estado e;
    bool nova_cor = false;
    int m;

    if (!strcasecmp(a[0], "desligada")) {
        if (n > 1)
            erro("\"luz desligada\" não tem opções");
        garantir_original();
        preparar_perfil(p);
        p[P_JOGO] = p[P_EFEITO] = 0;
        gravar_perfil(p);
        return;
    }
    for (m = 0; m < N_MODOS && strcasecmp(a[0], modos[m].nome); m++)
        ;
    if (m == N_MODOS)
        erro("modo desconhecido: \"%s\" (veja \"k568 nomes\")", a[0]);

    preparar_perfil(p);
    carregar_estado(&e);
    uint8_t *q = p + P_EFEITOS + m * 2;
    for (int i = 1; i < n; i += 2) {
        if (i + 1 >= n)
            erro("falta o valor de %s", a[i]);
        if (!strcmp(a[i], "--velocidade") && modos[m].velocidade) {
            q[1] = (q[1] & 0x0f) | (numero(a[i + 1], 1, 4, "a velocidade") - 1) << 4;
        } else if (!strcmp(a[i], "--brilho") && modos[m].brilho) {
            q[1] = (q[1] & 0xf0) | (numero(a[i + 1], 1, 4, "o brilho") - 1);
        } else if (!strcmp(a[i], "--cor") && modos[m].cor) {
            nova_cor = strcasecmp(a[i + 1], "colorido");
            if (nova_cor)
                ler_cor(a[i + 1], e.cores[m][0]);
            q[0] = (q[0] & 0xf0) | (nova_cor ? 0 : COLORIDO);
        } else {
            erro("o modo %s não aceita %s", modos[m].nome, a[i]);
        }
    }
    p[P_JOGO] = 0;
    p[P_EFEITO] = m + 1;

    garantir_original();
    if (nova_cor) {
        apagar_luzes(p);
        montar_cores(&e, d);
        enviar_bloco(CMD_CORES, PAG_CORES, d, TAM_DADOS);
        e.gravou_cores = 1;
        salvar_estado(&e);
    }
    gravar_perfil(p);
}

/* Uma cor por tecla. Os argumentos vêm em pares: tecla, cor, tecla, cor... */
static void cmd_jogo(int n, char **a)
{
    uint8_t p[TAM_DADOS], d[TAM_DADOS];
    struct estado e;
    int g = numero(a[0], 1, N_GRUPOS, "o grupo") - 1;

    if (n % 2 == 0)
        erro("use pares de tecla e cor: k568 jogo %d w ff0000", g + 1);
    carregar_estado(&e);
    for (int i = 1; i < n; i += 2) {
        uint8_t rgb[3];
        ler_cor(a[i + 1], rgb);
        if (!strcasecmp(a[i], "todas"))
            for (size_t t = 0; t < N_TECLAS; t++)
                memcpy(e.leds[g][teclas[t].led], rgb, 3);
        else
            memcpy(e.leds[g][exigir_tecla(a[i])->led], rgb, 3);
    }
    garantir_original();
    preparar_perfil(p);
    p[P_JOGO] = 1;
    p[P_EFEITO] = MODO_JOGO;
    p[P_GRUPO] = GRUPO_BASE + g;
    if (n > 1) {
        apagar_luzes(p);
        montar_leds(&e, g / 2, d);
        enviar_bloco(CMD_LEDS, PAG_LEDS + g / 2 * 4, d, 2 * 3 * N_MATRIZ);
        e.gravou_leds[g / 2] = 1;
        salvar_estado(&e);
    }
    gravar_perfil(p);
}

static void cmd_teclas(int n, char **a)
{
    uint8_t mapa[TAM_DADOS];
    (void)n, (void)a;
    ler_bloco(CMD_TECLAS, PAG_TECLAS, mapa);
    printf("%-16s %-24s %s\n", "tecla", "função", "com Fn");
    for (size_t i = 0; i < N_TECLAS; i++) {
        char normal[80], fn[80] = "-";
        uint8_t *p = lugar_da_tecla(mapa, &teclas[i], true);
        descrever(lugar_da_tecla(mapa, &teclas[i], false), normal, sizeof normal);
        if (p)
            descrever(p, fn, sizeof fn);
        printf("%-16s %-24s %s\n", teclas[i].nome, normal, fn);
    }
}

/* Lê a tabela inteira, troca os 4 bytes de uma tecla e grava tudo de volta. */
static void mudar_tecla(const char *nome, const char *acao, bool com_fn)
{
    uint8_t mapa[TAM_DADOS], cod[4];
    const struct tecla *t = exigir_tecla(nome);

    if (!strcmp(t->nome, "fn"))
        erro("a tecla Fn não pode ser alterada");
    if (strcasecmp(acao, "padrao"))
        ler_acao(acao, cod);
    else if (com_fn)
        por_codigo(cod, t->fn);
    else
        ler_acao(t->nome, cod);

    ler_bloco(CMD_TECLAS, PAG_TECLAS, mapa);
    uint8_t *p = lugar_da_tecla(mapa, t, com_fn);
    if (!p)
        erro("a tecla %s não tem uma segunda função com Fn", t->nome);
    if (!memcmp(p, cod, 4)) {
        printf("A tecla já está assim.\n");
        return;
    }
    garantir_original();
    memcpy(p, cod, 4);
    gravar_teclas(mapa);
}

static void cmd_tecla(int n, char **a) { (void)n; mudar_tecla(a[0], a[1], false); }
static void cmd_fn(int n, char **a) { (void)n; mudar_tecla(a[0], a[1], true); }

static void cmd_macro(int n, char **a)
{
    struct estado e;
    long vezes = 1;
    int id = numero(a[0], 1, N_MACROS, "a macro") - 1, i = 1;

    if (n > 2 && !strcmp(a[1], "--vezes")) {
        vezes = numero(a[2], 1, 65535, "o número de vezes");
        i = 3;
    }
    if (i >= n)
        erro("faltam os passos da macro");
    carregar_estado(&e);
    compilar_macro(e.macros[id], vezes, n - i, a + i);
    /* Cada bloco leva 8 macros de 128 bytes. */
    enviar_bloco(CMD_MACRO, PAG_MACRO + id / 8 * 4, e.macros[id / 8 * 8], TAM_DADOS);
    salvar_estado(&e);
    printf("Para usar: k568 tecla <tecla> macro:%d\n", id + 1);
}

static void cmd_backup(int n, char **a)
{
    (void)n;
    if (access(a[0], F_OK) == 0)
        erro("%s já existe", a[0]);
    salvar_backup(a[0]);
}

static void cmd_restaurar(int n, char **a)
{
    struct backup b;
    char cam[600];
    uint8_t atual[TAM_DADOS];

    if (n)
        snprintf(cam, sizeof cam, "%s", a[0]);
    else
        caminho_estado(cam, sizeof cam, "original.bin");
    FILE *f = fopen(cam, "rb");
    if (!f)
        erro("não consegui abrir %s: %s", cam, strerror(errno));
    bool ok = fread(&b, sizeof b, 1, f) == 1 && fgetc(f) == EOF &&
              !memcmp(b.magico, MAGICO_BACKUP, 8);
    fclose(f);
    if (!ok)
        erro("%s não é um backup do k568", cam);
    ler_bloco(CMD_PERFIL, 0, atual);     /* confirma que o teclado responde */
    gravar_teclas(b.teclas);
    gravar_perfil(b.perfil);
}

static void cmd_nomes(int n, char **a)
{
    (void)n, (void)a;
    printf("Modos de luz:");
    for (int i = 0; i < N_MODOS; i++)
        printf("%s %s (%s)", i ? "," : "", modos[i].nome, modos[i].original);
    printf("\n\nTeclas:");
    for (size_t i = 0; i < N_TECLAS; i++)
        printf(" %s", teclas[i].nome);
    printf("\n\nOutros códigos para ações:");
    for (size_t i = 0; i < sizeof extras / sizeof *extras; i++)
        printf(" %s", extras[i].nome);
    printf("\n\nMídia:");
    for (size_t i = 0; i < N_MIDIAS; i++)
        printf(" %s", midias[i].nome);
    printf("\n\nOutras ações: nada, padrao, macro:N, macro:N:segurar, macro:N:alternar\n");
}

static const char ajuda[] =
"Uso: k568 [--simular] <comando>\n"
"\n"
"  info                          mostra a iluminação atual\n"
"  json                          o mesmo, para outros programas\n"
"  luz <modo> [opções]           escolhe um efeito\n"
"      --cor RRGGBB|colorido  --velocidade 1-4  --brilho 1-4\n"
"  luz desligada                 apaga as luzes\n"
"  jogo <1-5> [tecla cor]...     uma cor por tecla (\"todas\" muda todas)\n"
"  teclas                        mostra o que cada tecla faz\n"
"  tecla <tecla> <ação>          muda a função de uma tecla\n"
"  fn <tecla> <ação>             muda a função dela com Fn\n"
"  macro <1-32> [--vezes N] <passos>\n"
"      a ctrl+c   aperta e solta     :a /a   só aperta, só solta\n"
"      200ms      espera depois do passo anterior\n"
"  backup <arquivo>              salva teclas e iluminação\n"
"  restaurar [arquivo]           volta ao backup (ou à configuração original)\n"
"  nomes                         lista modos, teclas e ações\n"
"\n"
"  --simular                     mostra os pacotes sem gravar no teclado\n";

/*
 * Cada comando é uma linha desta tabela, com um ponteiro para a função que o
 * executa. Para criar um comando novo, basta escrever a função e pôr uma linha.
 */
static const struct {
    const char *nome;
    int min, max;                /* quantidade de argumentos aceita */
    bool usa_teclado;
    void (*f)(int, char **);
} comandos[] = {
    {"info", 0, 0, true, cmd_info},
    {"json", 0, 0, true, cmd_json},
    {"luz", 1, 7, true, cmd_luz},
    {"jogo", 1, 1000, true, cmd_jogo},
    {"teclas", 0, 0, true, cmd_teclas},
    {"tecla", 2, 2, true, cmd_tecla},
    {"fn", 2, 2, true, cmd_fn},
    {"macro", 2, 1000, true, cmd_macro},
    {"backup", 1, 1, true, cmd_backup},
    {"restaurar", 0, 1, true, cmd_restaurar},
    {"nomes", 0, 0, false, cmd_nomes},
};

int main(int argc, char **argv)
{
    int i = 1;
    if (i < argc && !strcmp(argv[i], "--simular")) {
        simular = true;
        i++;
    }
    if (i >= argc || !strcmp(argv[i], "--ajuda") || !strcmp(argv[i], "--help")) {
        fputs(ajuda, i >= argc ? stderr : stdout);
        return i >= argc;
    }
    for (size_t c = 0; c < sizeof comandos / sizeof *comandos; c++) {
        if (strcmp(argv[i], comandos[c].nome))
            continue;
        int n = argc - i - 1;
        if (n < comandos[c].min || n > comandos[c].max)
            erro("argumentos errados para \"%s\" (veja k568 --ajuda)", argv[i]);
        if (comandos[c].usa_teclado)
            abrir_teclado();
        comandos[c].f(n, argv + i + 1);
        return 0;
    }
    erro("comando desconhecido: \"%s\" (veja k568 --ajuda)", argv[i]);
}
