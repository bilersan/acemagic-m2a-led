CC      ?= gcc
CFLAGS  ?= -O2 -Wall
PREFIX  ?= /usr/local
BINDIR   = $(DESTDIR)$(PREFIX)/bin

all: ec_rw acec

ec_rw: ec_rw.c
	$(CC) $(CFLAGS) -o $@ $<

acec: acec.c
	$(CC) $(CFLAGS) -o $@ $<

.PHONY: all install uninstall clean
install: ec_rw acec
	install -d $(BINDIR)
	install -m 0755 ec_rw  $(BINDIR)/ec_rw
	install -m 0755 acec   $(BINDIR)/acec
	install -m 0755 ledctl $(BINDIR)/ledctl

uninstall:
	rm -f $(BINDIR)/ec_rw $(BINDIR)/acec $(BINDIR)/ledctl

clean:
	rm -f ec_rw acec
