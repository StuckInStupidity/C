# Makefile des exemples reseau
#
#   make            compile tout
#   make protocols  les 4 programmes du livre (TCP et UDP)
#   make echo / make wget / make poll / make irc
#   make clean      supprime les executables

CC     = gcc
CFLAGS = -Wall -Wextra -g

PROTOCOLS = protocols/cli_TCP protocols/serv_TCP protocols/cli_UDP protocols/serv_UDP

all: protocols echo wget poll irc

protocols: $(PROTOCOLS)

protocols/%: protocols/%.c
	$(CC) $(CFLAGS) -o $@ $<

echo: echo.c core.c reseau.h
	$(CC) $(CFLAGS) -o $@ echo.c core.c

wget: http.c core.c reseau.h
	$(CC) $(CFLAGS) -o $@ http.c core.c

poll: poll.c core.c reseau.h
	$(CC) $(CFLAGS) -o $@ poll.c core.c

irc: irc/miniIRC

irc/miniIRC: irc/miniIRC.c irc/parser.c irc/parser.h core.c reseau.h
	$(CC) $(CFLAGS) -o $@ irc/miniIRC.c irc/parser.c core.c

clean:
	rm -f $(PROTOCOLS) echo wget poll irc/miniIRC output

.PHONY: all protocols irc clean