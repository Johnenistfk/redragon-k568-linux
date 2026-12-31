# make             compila o programa
# make check       roda os testes (não usa o teclado)
# make install     instala o comando em /usr/local/bin (use com sudo)
# make gui         compila e instala a interface gráfica (sem sudo)
# make check-gui   roda os testes da interface gráfica
# make uninstall   desfaz o make install (use com sudo)
# make uninstall-gui   desfaz o make gui (sem sudo)
# make clean       apaga os arquivos compilados

# -Wall e -Wextra ligam os avisos do compilador, que apontam erros comuns.
CFLAGS ?= -O2
CFLAGS += -std=c17 -Wall -Wextra
PREFIX ?= /usr/local

k568: k568.c
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $<

# -fsanitize encontra erros de memória e comportamento indefinido nos testes.
teste: teste.c k568.c
	$(CC) -std=c17 -Wall -Wextra -g -fsanitize=address,undefined -o $@ $<

check: teste
	./teste

install: k568
	install -Dm755 k568 $(DESTDIR)$(PREFIX)/bin/k568
	install -Dm644 org.k568.policy $(DESTDIR)/usr/share/polkit-1/actions/org.k568.policy

# A interface gráfica é instalada só para o usuário atual, sem sudo.
gui:
	gui/bin/build
	cmake --install gui/build --prefix $(HOME)/.local

check-gui:
	gui/bin/test

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/k568
	rm -f $(DESTDIR)/usr/share/polkit-1/actions/org.k568.policy

uninstall-gui:
	rm -f $(HOME)/.local/bin/k568-luzes
	rm -f $(HOME)/.local/share/applications/k568-luzes.desktop
	rm -f $(HOME)/.local/share/icons/hicolor/scalable/apps/k568-luzes.svg
	rm -rf $(HOME)/.local/share/licenses/k568-luzes

clean:
	rm -f k568 teste
	rm -rf gui/build

.PHONY: check gui check-gui install uninstall uninstall-gui clean
