# Como o código funciona

Guia para estudar o projeto. Os comentários do código explicam cada função; aqui está a
visão geral.

## A ideia central

O teclado guarda a configuração na própria memória. Então nada precisa ficar rodando: o
programa lê a configuração, muda o que você pediu, grava e termina.

São dois programas:

```
janela (C++ e QML)  ──executa──>  k568 (C)  ──ioctl──>  /dev/hidrawN  ──USB──>  teclado
   gui/                           k568.c
```

Só o `k568` conhece o protocolo. A janela monta uma linha de comando, igual à que você
digitaria, e lê o resultado. Assim cada parte pode ser estudada e testada sozinha.

## Parte 1: o comando em C

### O caminho dos dados

Exemplo com `k568 luz fixo --brilho 4`:

```
main()                       procura "luz" na tabela de comandos
 ├─ abrir_teclado()          1. acha o /dev/hidrawN certo, abre e larga o root
 └─ cmd_luz()
     ├─ preparar_perfil()    2. lê a configuração atual (ler_bloco)
     ├─ (altera os bytes)    3. muda só o brilho
     ├─ garantir_original()  4. faz o backup, se for a primeira vez
     └─ gravar_perfil()      5. envia (enviar_bloco) e lê de volta para conferir
```

### Ordem sugerida de leitura

1. **`main()` e a tabela `comandos`**, no fim do arquivo.
2. **`cmd_info()`**: só lê, sem gravar nada.
3. **`ler_bloco()` e `enviar_bloco()`**: a conversa com o teclado. Leia junto com o
   [protocolo](PROTOCOLO.md).
4. **`cmd_luz()`**: o ciclo completo de ler, mudar e gravar.
5. **`montar_cores()` e `montar_leds()`**: como as cores viram bytes.
6. **`ler_acao()` e `descrever()`**: texto em bytes, e bytes em texto.
7. **`compilar_macro()`**: a parte mais difícil.
8. **`teste.c`**: como testar isso sem o teclado.

### Conceitos de C que aparecem

| Conceito | Onde ver |
|---|---|
| Structs e tabelas constantes | `teclas[]`, `modos[]` |
| Ponteiros para função | tabela `comandos`, `enviar` e `receber` |
| Operações com bits (`>>`, `&`, `\|`) | `ler_cor()`, `cmd_luz()`, `ler_combinacao()` |
| Ordem dos bytes num número | `por_codigo()` |
| Aritmética de ponteiros | `lugar_da_tecla()` |
| Separar um texto em partes (`strsep`) | `ler_combinacao()` |
| Converter e validar números | `numero()` |
| Quantidade variável de argumentos | `erro()` |
| Falar com um dispositivo (`ioctl`) | `hid_enviar()`, `hid_receber()` |
| Gravar um arquivo sem risco de corromper | `salvar_arquivo()` |
| Usuários e permissões | `largar_root()` |

## Parte 2: a janela

### As duas linguagens

- **C++** (`backend.cpp`) guarda o estado e executa o `k568`.
- **QML** (`Main.qml`) descreve a tela. Quando um valor do C++ muda, a tela se atualiza
  sozinha.

| No C++ | O que o QML pode fazer |
|---|---|
| `Q_PROPERTY` | Ler o valor, como em `backend.busy` |
| `Q_INVOKABLE` | Chamar a função, como em `backend.apply()` |
| sinal `changed()` | Saber que precisa se redesenhar |

### O caminho de um clique

```
clique numa cor          ColorPicker.qml   emite picked("ff0000")
 └─ backend.set()        backend.cpp       muda só o estado editado
     └─ changed()        Main.qml          redesenha o teclado com a cor nova

botão Aplicar            Main.qml          chama backend.apply()
 └─ apply()              backend.cpp       compara o editado com o salvo
     └─ run()            backend.cpp       executa: k568 luz fixo --cor ff0000
```

### Como a janela e o comando conversam

`k568 json` descreve o estado em JSON. O código de saída diz o que aconteceu:

| Código | Significado | O que a janela faz |
|---|---|---|
| 0 | Deu certo | Mostra o teclado |
| 1 | Erro | Mostra a mensagem |
| 2 | Sem permissão | Mostra o botão Desbloquear |

Ao desbloquear, a janela executa o `k568` pelo `pkexec`, que pede a sua senha.

### Ordem sugerida de leitura

1. **`gui/src/main.cpp`**: como as peças são ligadas.
2. **`gui/src/backend.h`**: tudo o que a tela pode ler e pedir.
3. **`gui/src/backend.cpp`**: comece por `run()`, `load()` e `apply()`.
4. **`gui/src/Main.qml`**: a tela.
5. **`gui/src/Keyboard.qml`**: o desenho do teclado, feito só com código.
6. **`gui/src/ColorPicker.qml`**: o seletor de cor.

`theme` e `translator` acompanham o tema e o idioma do Omarchy. Deixe-os para o fim. Os
nomes no código da janela estão em inglês, como no modelo do Omarchy, e os textos da tela
são traduzidos em `gui/src/i18n/pt-BR.json`.

### Conceitos que aparecem

| Conceito | Onde ver |
|---|---|
| Sinais e funções lambda | `Backend::run()` |
| Executar um programa sem travar a tela | `Backend::run()` (`QProcess`) |
| Ler JSON | `Backend::load()` |
| Desfazer | `beginPaint()` e `undo()` |
| Componentes reutilizáveis | `Choice` e `Level`, em `Main.qml` |
| Criar itens a partir de uma lista | `Repeater`, em `Keyboard.qml` |
| Descobrir a tecla sob o mouse | `keyAt()`, em `Keyboard.qml` |
| Cor em matiz, saturação e brilho (HSV) | `ColorPicker.qml` |

## Algumas decisões

- **Ler antes de gravar.** O teclado recebe blocos inteiros. O programa lê o bloco, muda
  poucos bytes e devolve o resto como estava.
- **Conferir depois de gravar.** Luzes e teclas são lidas de volta e comparadas.
- **Cópia local das cores.** Não sabemos ler as cores do teclado, então o `k568` guarda
  em `~/.local/state/k568/estado.bin` as que gravou. Por isso a janela diz quando uma cor
  é desconhecida, em vez de inventar uma.
- **Largar o root cedo.** Ele só é necessário para abrir o teclado.
- **Nada automático.** A janela só grava quando você clica em Aplicar.

## Testes

```bash
make check         # o comando
make check-gui     # a janela
```

Nenhum deles usa o teclado real.

- **`teste.c`** troca `enviar()` e `receber()` por um teclado falso, que guarda os blocos
  na memória. Ele inclui o `k568.c` inteiro com `#include`, para alcançar as funções
  `static`. É compilado com o **AddressSanitizer** e o **UBSan**, que interrompem o
  programa ao encontrar erros de memória e comportamento indefinido. No Fedora, instale
  antes `libasan` e `libubsan`.
- **`gui/tests/`** usa um `k568` falso, que anota como foi chamado. Os testes abrem a
  janela sem tela, clicam e digitam nela e conferem os comandos gerados.

## Exercícios

Do mais fácil ao mais difícil:

1. Troque uma das cores prontas em `ColorPicker.qml` e rode `make gui`.
2. Aceite nomes de cores em `ler_cor()`, como `vermelho`.
3. Crie um comando `k568 brilho <1-4>` que mude só o brilho do efeito atual.
4. Crie na janela um botão que pinte só as teclas W, A, S e D.
5. Anime o desenho do teclado no efeito Onda.
6. Crie uma página na janela para trocar a função das teclas.

Use `--simular` para ver os pacotes antes de gravar, e escreva um teste para cada
mudança.
