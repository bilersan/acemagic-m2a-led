CC      ?= gcc
CFLAGS  ?= -O2 -Wall
PREFIX  ?= /usr/local
BINDIR   = $(DESTDIR)$(PREFIX)/bin

ec_rw: ec_rw.c
	$(CC) $(CFLAGS) -o $@ $<

.PHONY: install uninstall clean
install: ec_rw
	install -d $(BINDIR)
	install -m 0755 ec_rw  $(BINDIR)/ec_rw
	install -m 0755 ledctl $(BINDIR)/ledctl

uninstall:
	rm -f $(BINDIR)/ec_rw $(BINDIR)/ledctl

clean:
	rm -f ec_rw
