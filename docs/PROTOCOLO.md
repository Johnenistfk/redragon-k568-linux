# Como o teclado se comunica

Descoberto pela leitura do programa oficial para Windows e conferido num emulador e
no teclado real (veja [Como foi descoberto](#como-foi-descoberto)).

Os números em `fonte assim` estão em hexadecimal, exceto quando indicado.

## Interface

USB `258a:0016`, segunda interface (`input1`). A configuração passa por dois
*feature reports* HID:

| Report | Tamanho com o ID | Uso |
|---|---|---|
| 5 | 6 bytes | pede uma leitura |
| 6 | 1032 bytes | leva os dados, nos dois sentidos |

Para ler, envia-se `05 CMD PAG 00 00 00`, espera-se 10 ms e lê-se o report 6.
Para gravar, envia-se só o report 6:

```
byte   0    1    2    3    4           5  6  7   8...
       06   CMD  PAG  00   40 (ou 00)  00 00 00  dados
```

| CMD | PAG | Conteúdo | Leitura |
|---|---|---|---|
| `03` | `00` | perfil de iluminação (136 bytes; byte 4 = `00`) | `83` |
| `04` | `c8` | funções das teclas | `84` |
| `05` | `cc` `d0` `d4` `d8` | macros, 8 por página | não usada pelo original |
| `08` | `a8` | 7 cores para cada efeito | não usada pelo original |
| `09` | `ac` `b0` `b4` | cores por tecla, 2 grupos por página | não usada pelo original |

O **feature report** é um bloco de configuração do padrão HID, separado das teclas
digitadas. O comando de leitura é o de gravação com `80` somado: `03` grava o perfil e
`83` o lê.

As posições abaixo são contadas a partir do início dos dados (byte 8).

## Perfil (`03`)

| Posição | Conteúdo |
|---|---|
| 0 | perfil ativo (sempre 0) |
| 12 | 1 = modo jogo (uma cor por tecla) |
| 13 | efeito: 1 a 13; 14 no modo jogo; 0 = luz desligada |
| 14 | `20` + grupo do modo jogo (0 a 4) |
| 26 + 2×(efeito−1) | nibble baixo: cor 0 a 6, ou 7 = colorido |
| 27 + 2×(efeito−1) | nibble alto: velocidade−1; baixo: brilho−1 (0 a 3) |
| 70, 71 | `5a a5`, marca de perfil válido |

## Teclas (`04`)

| Posição | Conteúdo |
|---|---|
| `000` | 132 funções de 4 bytes, na ordem coluna×6 + linha |
| `210` | 48 funções: teclas com Fn, quando o Fn está solto |
| `2d0` | 48 funções: as mesmas teclas, com Fn apertado |

| Bytes | Função |
|---|---|
| `00 00 MM KK` | tecla HID `KK` com os modificadores `MM` |
| `02 00 00 NN` | procure nas tabelas de Fn, posição `NN` |
| `04 00 CC CC` | mídia (página HID *Consumer*) |
| `06 00 00 KK` | modificador sozinho |
| `10 00 RR NN` | macro `NN`; `RR`: 1 = N vezes, 4 = enquanto segura, 5 = até apertar outra tecla |
| `20 00 00 00` | tecla Fn |
| `0b` a `0e`, `12` | funções internas (luz, bloqueio da tecla Windows etc.) |

## Macros (`05`)

Cada uma ocupa 128 bytes: repetições (2 bytes, o maior primeiro) e eventos.

```
[80 se apertou | espera em ms] [tecla]                      espera de 3 a 127 ms
[80 se apertou | resto] [tecla] 00 03 [centenas, 2 bytes]   espera maior
```

## Cores

- **Por efeito (`08`)**: a cor `c` do efeito `n` fica em `21×n + 3×c`, na ordem
  azul, verde, vermelho.
- **Por tecla (`09`)**: cada grupo tem 132 bytes de azul, 132 de verde e 132 de
  vermelho. A ordem das teclas é linha×22 + coluna, diferente da tabela de funções.

### Exemplo

Laranja (`ff8000`) como primeira cor do efeito Fixo, o 5º. A posição é
21×5 + 3×0 = 105 (decimal), e os bytes vão invertidos:

```
posição   105  106  107
          00   80   ff
          azul verde vermelho
```

### Ordem de gravação

O original desliga o efeito (posições 13 e 14 em 0) antes de gravar cores e grava
o perfil definitivo por último. O `k568` faz o mesmo.

## O que foi confirmado

No teclado real: leitura, gravação e restauração do perfil e das teclas, efeitos, brilho
e cores, tanto por efeito quanto por tecla. As macros e as funções com Fn só foram
comparadas com o programa original no emulador.

## Como foi descoberto

1. **O dispositivo.** Os arquivos `/sys/class/hidraw/*/device/uevent` mostram o ID do
   teclado, e o `report_descriptor`, na mesma pasta, os tamanhos dos reports 5 e 6.
2. **O instalador.** Os arquivos foram extraídos sem executar nada. O principal é o
   `OemDrv.exe`, um programa de 32 bits em código de máquina.
3. **O código.** Com `pefile` e `capstone`, duas bibliotecas de Python, o código de
   máquina virou assembly. As chamadas do Windows que enviam feature reports levaram às
   funções que montam cada pacote.
4. **A conferência.** O emulador de CPU `unicorn` executou só essas funções, sem Windows
   nem teclado, e os pacotes gerados foram comparados com os do `k568`. Alguns deles
   estão no `teste.c`, marcados com "original".
5. **O teste.** Primeiro uma leitura, depois um backup e só então uma mudança pequena,
   conferindo que apenas os bytes esperados tinham mudado.

O programa oficial traz também uma ferramenta que regrava o firmware. Ela não
foi executada: um erro ao regravar pode inutilizar o teclado.
