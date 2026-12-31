# redragon-k568-linux

Configura o teclado **Redragon Dark Avenger K568RGB-2 (ABNT2)** no Linux: luzes,
cor de cada tecla, funções das teclas e macros. O programa oficial só funciona no
Windows.

![Janela do Redragon K568](docs/janela.png)

- Comando `k568` em C, sem dependências além da libc
- Janela **Redragon K568** em Qt, opcional, para escolher luzes e cores
- Não fica rodando: a configuração é gravada no próprio teclado

**Quer entender ou estudar o projeto?** Veja [como o código funciona](docs/CODIGO.md)
e [como o teclado se comunica](docs/PROTOCOLO.md).

## Compatibilidade

Testado em um computador com Omarchy (Arch Linux). Deve funcionar em outras
distribuições, mas isso ainda não foi testado.

Para saber se o seu teclado tem o mesmo ID, rode:

```bash
grep -l "0003:0000258A:00000016" /sys/class/hidraw/*/device/uevent
```

Devem aparecer dois caminhos, como `/sys/class/hidraw/hidraw1/device/uevent`.

> **Atenção:** outros teclados usam este mesmo ID. Confira também se o modelo na
> etiqueta é **K568RGB-2** com layout **ABNT2**. Não use o programa em outro modelo.

O que já foi testado no teclado real:

| Recurso | Situação |
|---|---|
| Ler, fazer backup e restaurar | Testado |
| Efeitos, brilho e cores | Testado |
| Trocar a função de uma tecla | Testado |
| Macros e funções com Fn | Só conferidos com os pacotes do programa original |

## Instalação

### 1. Instale as ferramentas

Para o comando `k568`:

| Distribuição | Comando |
|---|---|
| Arch, Omarchy, Manjaro | `sudo pacman -S --needed base-devel git` |
| Debian, Ubuntu, Mint | `sudo apt install build-essential git` |
| Fedora | `sudo dnf install gcc make git` |

Para a janela, é preciso também o `cmake`, um compilador de C++, o polkit e o
**Qt 6.6 ou mais novo**. No Arch, Omarchy e Manjaro:

```bash
sudo pacman -S --needed cmake polkit qt6-base qt6-declarative qt6-svg qt6-wayland
```

Em outras distribuições, procure os pacotes de desenvolvimento do Qt 6 com os mesmos
módulos: Base, Declarative (Qt Quick), SVG e Wayland. O Ubuntu 24.04 traz o Qt 6.4,
que é antigo demais para a janela; o comando funciona sem ela.

### 2. Baixe o projeto

```bash
git clone https://github.com/Johnenistfk/redragon-k568-linux.git
cd redragon-k568-linux
```

### 3. Instale o comando

```bash
make
sudo make install
```

### 4. Instale a janela (opcional)

Sem `sudo`, porque a instalação é só para o seu usuário:

```bash
make gui
```

Pronto: abra **Redragon K568** no menu de aplicativos.

## Janela

1. Se aparecer **Desbloquear**, clique e digite a sua senha.
2. Em **Efeitos**, escolha um efeito e ajuste cor, brilho e velocidade. Em **Tecla por
   tecla**, escolha uma cor e clique ou arraste sobre as teclas do desenho.
3. Clique em **Aplicar**. Nada vai para o teclado antes disso.

| Tecla | Ação |
|---|---|
| Espaço | Aplicar no teclado |
| 1 / 2 | Efeitos / tecla por tecla |
| ← / → | Efeito anterior / seguinte |
| A | Pintar todas as teclas |
| Ctrl+Z | Desfazer a pintura |
| F5 | Ler o teclado de novo |
| ? | Mostrar os atalhos |
| Q | Sair |

A janela muda só as luzes. Para teclas e macros, use o comando.

## Linha de comando

O acesso ao teclado exige `sudo`.

### Luzes

```bash
sudo k568 info                                  # iluminação atual
sudo k568 luz fixo --cor ff8000 --brilho 4
sudo k568 luz onda --cor colorido --velocidade 2
sudo k568 luz desligada
sudo k568 jogo 1 todas 000020 w ff0000          # uma cor por tecla
```

### Teclas

```bash
sudo k568 teclas                                # o que cada tecla faz
sudo k568 tecla capslock esc
sudo k568 tecla pause ctrl+shift+m
sudo k568 fn f1 calculadora                     # função com Fn
sudo k568 tecla capslock padrao                 # desfaz
```

### Macros

```bash
sudo k568 macro 1 --vezes 3 ctrl+c 200ms ctrl+v
sudo k568 tecla scrolllock macro:1              # ou macro:1:segurar, macro:1:alternar
```

### Ajuda

```bash
k568 nomes                                      # todos os modos, teclas e ações
k568 --ajuda
```

`--simular` antes do comando mostra os pacotes sem gravar nada:

```bash
sudo k568 --simular luz fixo --brilho 4
```

## Voltar atrás

Antes da primeira mudança de luz ou tecla, o programa salva a configuração em
`~/.local/state/k568/original.bin`. Para voltar a ela:

```bash
sudo k568 restaurar
```

Isso recupera as teclas, o efeito, o brilho e a velocidade. **Cores e macros não
voltam**, porque o programa oficial não mostra como lê-las do teclado. Se você gosta da
cor atual, anote-a antes de trocar.

## Problemas comuns

| Mensagem ou sintoma | O que fazer |
|---|---|
| `teclado não encontrado (USB 258a:0016)` | Confira o cabo USB e o comando da seção [Compatibilidade](#compatibilidade). |
| `sem permissão para abrir /dev/hidraw...` | Use `sudo` antes do comando. |
| `há mais de um teclado compatível` | Deixe só um conectado. |
| A janela diz que o `k568` não está instalado | Faça o passo 3 da instalação e clique em **Tentar de novo**. |
| A senha não é pedida ao desbloquear | Falta um agente do polkit na sua área de trabalho. O Omarchy, o GNOME e o KDE já têm um. |
| As teclas aparecem em cinza na janela | A cor atual é desconhecida. Ela aparece depois que você aplicar uma. |

## Atualizar

```bash
git pull
make
sudo make install
make gui
```

## Desinstalar

```bash
sudo make uninstall
make uninstall-gui
```

A configuração continua gravada no teclado. O backup e as cores ficam em
`~/.local/state/k568`; apague a pasta se não quiser guardá-los.

## Limitações

- **Cores anteriores:** na primeira vez que você muda uma cor, as que foram feitas no
  Windows são substituídas pelas de fábrica: as de todos os efeitos ou as do par de
  conjuntos que você mudou.
- **Macros anteriores:** as do Windows são apagadas em grupos de 8 quando você grava uma.
- **Firmware:** o programa não atualiza nem recupera o firmware do teclado.

## Por que pedir a senha?

Uma regra do udev dispensaria a senha, mas deixaria qualquer programa da sua sessão ler
o que é digitado e reprogramar o teclado. Como a configuração é ocasional, pedir a senha
é a opção mais segura. O `k568` usa o poder de root só para abrir o teclado e o larga em
seguida.

## Arquivos

| Arquivo | Para que serve |
|---|---|
| `k568.c` | O comando, que fala com o teclado |
| `teste.c` | Testes do comando (`make check`) |
| `gui/` | A janela e os testes dela (`make check-gui`) |
| `org.k568.policy` | Permite que a janela peça a senha |
| `Makefile` | Comandos para compilar, testar e instalar |
| `docs/` | Explicações do código e do protocolo |

## Aviso

Projeto independente, sem ligação com a Redragon. O protocolo foi descoberto por
engenharia reversa, para permitir o uso do teclado no Linux. Nenhum arquivo do
programa original faz parte deste repositório. Use por sua conta e risco.

## Licença

[MIT](LICENSE): você pode usar, modificar e distribuir, desde que mantenha os avisos
de direitos autorais. A base da janela (tema, idioma e estrutura) vem do modelo de
aplicativos do [Omarchy](https://github.com/omacom/omarchy), de David Heinemeier
Hansson, também MIT.
