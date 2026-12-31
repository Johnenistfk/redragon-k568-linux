# redragon-k568-linux

Configura o teclado **Redragon Dark Avenger K568RGB-2 (ABNT2)** no Linux: luzes,
funções das teclas e macros. O programa oficial só funciona no Windows.

- Comando em C, sem dependências além da libc, e uma janela opcional em Qt
- Não fica rodando: a configuração é gravada no próprio teclado

> **Estado:** testado no teclado real: leitura, backup, restauração, efeitos,
> brilho e troca de função de uma tecla. **Ainda não testados nele:** `--cor`,
> cores por tecla (`jogo`), macros e funções com Fn. Esses pacotes conferem com os
> do programa original num emulador.

**Quer estudar o projeto?** Comece pelos comentários de `k568.c` e veja
[como o teclado se comunica](docs/PROTOCOLO.md).

## Instalação

```bash
make
sudo make install      # o comando k568
make gui               # a janela "K568 Luzes" (opcional, sem sudo)
```

A janela precisa de `cmake` e do Qt 6 (`qt6-base`, `qt6-declarative`, `qt6-svg` e
`qt6-wayland`), que já vêm no Omarchy.

## Janela

Abra **K568 Luzes** no menu de aplicativos. Ela muda efeitos, cores, brilho,
velocidade e a cor de cada tecla. Nada vai para o teclado antes de **Aplicar**.
Quando precisa, ela pede a sua senha; é o comando `k568` que acessa o teclado.

| Tecla | Ação |
|---|---|
| Espaço | aplicar no teclado |
| 1 / 2 | efeitos / tecla por tecla |
| ← / → | efeito anterior / seguinte |
| A | pintar todas as teclas |
| Ctrl+Z | desfazer a pintura |
| F5 | ler o teclado de novo |
| ? | mostrar os atalhos |
| Q | sair |

## Linha de comando

O acesso ao teclado exige `sudo`.

```bash
sudo k568 info                                  # iluminação atual
sudo k568 luz fixo --cor ff8000 --brilho 4
sudo k568 luz onda --cor colorido --velocidade 2
sudo k568 luz desligada
sudo k568 jogo 1 todas 000020 w ff0000          # uma cor por tecla

sudo k568 teclas                                # o que cada tecla faz
sudo k568 tecla capslock esc
sudo k568 tecla pause ctrl+shift+m
sudo k568 fn f1 calculadora                     # função com Fn
sudo k568 tecla capslock padrao                 # desfaz

sudo k568 macro 1 --vezes 3 ctrl+c 200ms ctrl+v
sudo k568 tecla scrolllock macro:1              # ou macro:1:segurar, macro:1:alternar

k568 nomes                                      # todos os modos, teclas e ações
```

`--simular` antes do comando mostra os pacotes sem gravar nada.

## Voltar atrás

Antes da primeira mudança de luz ou tecla, o programa salva a configuração em
`~/.local/state/k568/original.bin`. Para voltar a ela:

```bash
sudo k568 restaurar
```

Isso recupera as teclas e o efeito de luz. **Cores e macros não voltam**, porque
o programa oficial não mostra como lê-las do teclado.

## Limitações

- **Cores e macros anteriores:** as cores feitas no Windows podem ser
  substituídas pelas de fábrica quando você muda uma cor. As macros do Windows
  são apagadas em grupos de 8 quando você grava uma.
- **Firmware:** o programa não atualiza nem recupera o firmware do teclado.
- **Outros teclados:** o ID USB `258a:0016` é usado por vários modelos. Não use
  este programa em outro modelo.

## Por que sudo?

Uma regra do udev dispensaria o `sudo`, mas deixaria qualquer programa da sua
sessão ler o que é digitado e reprogramar o teclado. Como a configuração é
ocasional, o `sudo` é a opção mais segura.

## Aviso

Projeto independente, sem ligação com a Redragon. O protocolo foi descoberto por
engenharia reversa, para permitir o uso do teclado no Linux. Nenhum arquivo do
programa original faz parte deste repositório. Use por sua conta e risco.

## Licença

[MIT](LICENSE).
