/*
 * Testes do k568 (make check). Não usam o teclado: enviar() e receber() são
 * trocadas por um teclado falso, que guarda os blocos na memória.
 *
 * Os bytes marcados com "original" foram obtidos executando as rotinas do
 * programa da Redragon num emulador de CPU, sem hardware.
 */
#define main k568_main
#include "k568.c"
#undef main
#include <assert.h>
#include <sys/wait.h>

static uint8_t perfil[TAM_DADOS], mapa[TAM_DADOS], cores[TAM_DADOS];
static uint8_t leds[3][TAM_DADOS], macros[4][TAM_DADOS];
static uint8_t pedido;
static bool estragar;            /* simula uma resposta ruim */
static int gravacoes;

static int falso_enviar(uint8_t *b, size_t tam)
{
    if (b[0] == 5) {
        assert(tam == TAM_PEDIDO);
        assert((b[1] == 0x83 && b[2] == 0) || (b[1] == 0x84 && b[2] == 0xc8));
        pedido = b[1];
        return tam;
    }
    assert(b[0] == 6 && tam == TAM_BLOCO);
    assert(b[4] == (b[1] == 3 ? 0 : 0x40) && !b[3] && !b[5] && !b[6] && !b[7]);
    gravacoes++;
    uint8_t *d = b + INICIO_DADOS;
    switch (b[1]) {
    case 3: assert(b[2] == 0); memcpy(perfil, d, TAM_PERFIL); break;
    case 4: assert(b[2] == 0xc8); memcpy(mapa, d, TAM_DADOS); break;
    case 8: assert(b[2] == 0xa8); memcpy(cores, d, TAM_DADOS); break;
    case 9: assert(b[2] >= 0xac && b[2] <= 0xb4 && b[2] % 4 == 0);
            memcpy(leds[(b[2] - 0xac) / 4], d, TAM_DADOS); break;
    case 5: assert(b[2] >= 0xcc && b[2] <= 0xd8 && b[2] % 4 == 0);
            memcpy(macros[(b[2] - 0xcc) / 4], d, TAM_DADOS); break;
    default: assert(!"comando desconhecido");
    }
    return tam;
}

static int falso_receber(uint8_t *b, size_t tam)
{
    assert(tam == TAM_BLOCO && b[0] == 6);
    b[1] = estragar ? 0 : pedido;
    memcpy(b + INICIO_DADOS, pedido == 0x83 ? perfil : mapa, TAM_DADOS);
    return tam;
}

/* Roda um comando que deve falhar. erro() chama exit(), daí o fork(). */
static void falha(void (*f)(int, char **), int n, char **a)
{
    int st;
    pid_t p = fork();
    if (!p) {
        if (!freopen("/dev/null", "w", stderr))
            _exit(9);
        f(n, a);
        _exit(0);
    }
    waitpid(p, &st, 0);
    assert(WIFEXITED(st) && WEXITSTATUS(st) == 1);
}

#define N(a) ((int)(sizeof(a) / sizeof *(a)))
#define RODA(f, ...) do { char *a_[] = {__VA_ARGS__}; f(N(a_), a_); } while (0)
#define FALHA(f, ...) do { char *a_[] = {__VA_ARGS__}; falha(f, N(a_), a_); } while (0)

static void confere_acao(const char *texto, uint32_t esperado, const char *volta)
{
    uint8_t c[4], e[4];
    char s[80];
    ler_acao(texto, c);
    por_codigo(e, esperado);
    assert(!memcmp(c, e, 4));
    descrever(c, s, sizeof s);
    assert(!strcmp(s, volta));
}

int main(void)
{
    char dir[] = "/tmp/k568-teste-XXXXXX", cam[600];
    assert(mkdtemp(dir));
    assert(freopen("/dev/null", "w", stdout));   /* mensagens dos comandos */
    setenv("K568_ESTADO", dir, 1);
    enviar = falso_enviar;
    receber = falso_receber;

    /* Teclado falso de fábrica: F1 usa a posição 1 das tabelas de Fn. */
    for (size_t i = 0; i < N_TECLAS; i++)
        if (strcmp(teclas[i].nome, "fn"))
            ler_acao(teclas[i].nome, mapa + teclas[i].matriz * 4);
    por_codigo(mapa + 59 * 4, 0x20000000);
    por_codigo(mapa + 12 * 4, 0x02000001);
    por_codigo(mapa + T_FN_SOLTA + 4, 0x3a);
    por_codigo(mapa + T_FN_JUNTO + 4, 0x04000183);
    memset(perfil + P_EFEITOS, 0x22, N_MODOS * 2);
    perfil[P_EFEITO] = 1;
    perfil[P_GRUPO] = 0x20;
    perfil[100] = 0x77;                      /* byte que não conhecemos */
    uint8_t mapa0[TAM_DADOS], perfil0[TAM_DADOS];
    memcpy(mapa0, mapa, TAM_DADOS);
    memcpy(perfil0, perfil, TAM_DADOS);

    /* As posições não podem se repetir nem sair da matriz. */
    bool vm[N_MATRIZ] = {0}, vl[N_MATRIZ] = {0};
    for (size_t i = 0; i < N_TECLAS; i++) {
        assert(teclas[i].matriz < N_MATRIZ && !vm[teclas[i].matriz]);
        assert(teclas[i].led < N_MATRIZ && !vl[teclas[i].led]);
        vm[teclas[i].matriz] = vl[teclas[i].led] = true;
    }

    /* Códigos (original). */
    confere_acao("a", 0x00000004, "a");
    confere_acao("ctrl+c", 0x00000106, "ctrl+c");
    confere_acao("ctrl", 0x060000e0, "ctrl");
    confere_acao("altgr", 0x060000e6, "altgr");
    confere_acao("vol+", 0x040000e9, "vol+");
    confere_acao("nada", 0, "nada");
    confere_acao("macro:1", 0x10000100, "macro:1");
    confere_acao("macro:32:segurar", 0x1000041f, "macro:32:segurar");
    confere_acao("macro:2:alternar", 0x10000501, "macro:2:alternar");
    confere_acao("ctrl+shift", 0x00000300, "ctrl+shift");

    /* Macro (original): 3 vezes, esperas de 50, 250, 1 e 127 ms. */
    static const uint8_t esperado[] = {0, 3, 0xb2, 4, 0x32, 4, 0, 3, 0, 2,
                                       0x83, 0xe0, 0x7f, 0xe0};
    uint8_t m[TAM_MACRO];
    size_t n = 2;
    memset(m, 0, sizeof m);
    m[1] = 3;
    n = evento(m, n, true, 4, 50);
    n = evento(m, n, false, 4, 250);
    n = evento(m, n, true, 0xe0, 1);
    n = evento(m, n, false, 0xe0, 127);
    assert(n == sizeof esperado && !memcmp(m, esperado, n) && !m[n]);

    RODA(cmd_macro, "9", "--vezes", "2", "ctrl+c", "200ms", ":a", "/a");
    static const uint8_t mac[] = {0, 2, 0x8a, 0xe0, 0x8a, 6, 0x0a, 6, 3, 0xe0,
                                  0, 3, 0, 2, 0x8a, 4, 0x0a, 4, 0, 0};
    assert(!memcmp(macros[1], mac, sizeof mac));
    RODA(cmd_macro, "10", "b");              /* não apaga a vizinha */
    assert(!memcmp(macros[1], mac, sizeof mac) && macros[1][128 + 3] == 5);
    FALHA(cmd_macro, "1", ":a");             /* tecla ficaria presa */
    FALHA(cmd_macro, "1", "200ms");
    FALHA(cmd_macro, "33", "a");
    char *longa[70];
    longa[0] = "1";
    for (int i = 1; i < 70; i++)
        longa[i] = "a";
    falha(cmd_macro, 70, longa);

    /* Teclas: muda só os 4 bytes certos. */
    RODA(cmd_tecla, "capslock", "esc");
    assert(mapa[3 * 4 + 3] == 0x29);
    RODA(cmd_tecla, "f1", "mudo");
    assert(mapa[12 * 4] == 2 && mapa[T_FN_SOLTA + 4] == 4 && mapa[T_FN_SOLTA + 7] == 0xe2);
    RODA(cmd_fn, "f1", "play");
    assert(mapa[T_FN_JUNTO + 7] == 0xcd);
    FALHA(cmd_fn, "q", "play");
    FALHA(cmd_tecla, "fn", "a");
    FALHA(cmd_tecla, "a", "xyz");
    FALHA(cmd_tecla, "a", "macro:0");
    RODA(cmd_tecla, "capslock", "padrao");
    RODA(cmd_tecla, "f1", "padrao");
    RODA(cmd_fn, "f1", "padrao");
    assert(!memcmp(mapa, mapa0, TAM_DADOS));

    /* Luz (original: modo 5, velocidade 2, brilho 4 = 00 05 .. 00 13). */
    RODA(cmd_luz, "cobra", "--velocidade", "2", "--brilho", "4", "--cor", "ff8001");
    assert(perfil[P_JOGO] == 0 && perfil[P_EFEITO] == 1);
    assert((perfil[P_EFEITOS] & 15) == 0 && perfil[P_EFEITOS + 1] == 0x13);
    assert(perfil[P_MAGICO] == 0x5a && perfil[P_MAGICO + 1] == 0xa5);
    assert(perfil[P_GRUPO] == 0x20 && perfil[100] == 0x77);
    assert(cores[20] == 0 && cores[21] == 1 && cores[22] == 0x80 && cores[23] == 0xff);
    RODA(cmd_luz, "cobra", "--cor", "colorido");
    assert((perfil[P_EFEITOS] & 15) == 7 && perfil[P_EFEITOS + 1] == 0x13);
    FALHA(cmd_luz, "fixo", "--velocidade", "2");
    FALHA(cmd_luz, "fixo", "--brilho", "5");
    FALHA(cmd_luz, "fixo", "--brilho");
    FALHA(cmd_luz, "fixo", "--cor", "vermelho");
    RODA(cmd_luz, "desligada");
    assert(perfil[P_JOGO] == 0 && perfil[P_EFEITO] == 0);

    /* Modo jogo (original: grupo 3 = 01 0e 22). */
    RODA(cmd_jogo, "3", "w", "010203");
    assert(perfil[P_JOGO] == 1 && perfil[P_EFEITO] == 0x0e && perfil[P_GRUPO] == 0x22);
    assert(leds[1][46] == 3 && leds[1][132 + 46] == 2 && leds[1][264 + 46] == 1);
    RODA(cmd_jogo, "4", "todas", "0000ff");
    assert(leds[1][46] == 3 && leds[1][396 + 46] == 255 && !leds[1][396 + 264 + 46]);
    FALHA(cmd_jogo, "6");
    FALHA(cmd_jogo, "1", "w");

    struct estado est;
    carregar_estado(&est);
    assert(est.gravou_cores && est.gravou_leds[1] && !est.gravou_leds[0]);

    /* Resposta ruim e simulação não podem gravar nada. */
    int antes = gravacoes;
    estragar = true;
    FALHA(cmd_tecla, "a", "b");
    estragar = false;
    simular = true;
    RODA(cmd_tecla, "a", "b");
    RODA(cmd_luz, "neon", "--velocidade", "1");
    simular = false;
    assert(gravacoes == antes);

    /* Volta à cópia feita antes da primeira gravação de teclas ou luz. */
    cmd_restaurar(0, NULL);
    assert(!memcmp(mapa, mapa0, TAM_DADOS) && !memcmp(perfil, perfil0, TAM_PERFIL));

    caminho_estado(cam, sizeof cam, "original.bin");
    unlink(cam);
    caminho_estado(cam, sizeof cam, "estado.bin");
    unlink(cam);
    assert(!rmdir(dir));
    fprintf(stderr, "Todos os testes passaram.\n");
}
