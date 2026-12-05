include config.mk

SRCDIR = src
LIBDIR = lib
LUADIR = lua
BUILDDIR = build
DOCSDIR = docs
BIN = $(BUILDDIR)/radium

SRC = $(wildcard $(SRCDIR)/*.c $(SRCDIR)/*/*.c $(SRCDIR)/*/*/*.c $(SRCDIR)/*/*/*/*.c)
LIBSRC = $(wildcard $(LIBDIR)/*/*.c)
OBJ = $(patsubst $(SRCDIR)/%.c, $(BUILDDIR)/%.o, $(SRC)) \
	$(patsubst %.c, $(BUILDDIR)/%.o, $(LIBSRC))
SHADERSRC = $(wildcard $(SRCDIR)/compositor/shaders/*)
SHADERS = $(patsubst $(SRCDIR)/%, $(BUILDDIR)/%.h, $(SHADERSRC))

ifeq ($(shell test -t 2 && echo 1),1)
RED = \033[31m
GREEN = \033[32m
BLUE = \033[34m
RESET = \033[0m
endif

ifeq ($(V),1)
msg =
else
Q = @
msg = printf '  $(2)%-7s$(RESET) %s\n' $(1) $(3);
endif

all: $(BIN) compile_flags.txt

compile_flags.txt: config.mk Makefile
	$(Q)$(call msg,GEN,$(BLUE),$@)printf '%s\n' $(CFLAGS) -I$(BUILDDIR)/compositor > $@

$(BUILDDIR)/%.o: $(SRCDIR)/%.c
	@mkdir -p $(@D)
	$(Q)$(call msg,CC,$(GREEN),$<)$(CC) -c $(CFLAGS) $< -o $@

$(BUILDDIR)/compositor/shaders/%.h: $(SRCDIR)/compositor/shaders/%
	@mkdir -p $(@D)
	$(Q)$(call msg,GEN,$(BLUE),$@)sed -e '/^#include "[^"]*"$$/!{s/\\/\\\\/g;s/"/\\"/g;s/.*/"&\\n"/;}' \
		-e 's/^#include "\([^"]*\)"$$/#include "\1.h"/' $< > $@

$(BUILDDIR)/compositor/render.o: $(SHADERS)
$(BUILDDIR)/compositor/render.o: CFLAGS += -I$(BUILDDIR)/compositor

$(BUILDDIR)/$(LIBDIR)/%.o: $(LIBDIR)/%.c
	@mkdir -p $(@D)
	$(Q)$(call msg,CC,$(GREEN),$<)$(CC) -c $(CFLAGS) $< -o $@

$(BIN): $(OBJ) | $(BUILDDIR)
	$(Q)$(call msg,LD,$(BLUE),$@)$(CC) -o $@ $(OBJ) $(LDFLAGS)

$(BUILDDIR):
	@mkdir -p $(BUILDDIR)

clean:
	$(Q)$(call msg,RM,$(RED),$(BUILDDIR))rm -rf $(BUILDDIR) radium-$(VERSION).tar.gz

dist: clean
	$(Q)$(call msg,DIST,$(BLUE),radium-$(VERSION).tar.gz)mkdir -p radium-$(VERSION) && \
		cp -R LICENSE Makefile README.md config.mk init.lua radium.desktop radiumwm.svg $(SRCDIR) $(LIBDIR) $(LUADIR) $(DOCSDIR) radium-$(VERSION) && \
		tar -cf radium-$(VERSION).tar radium-$(VERSION) && \
		gzip radium-$(VERSION).tar && \
		rm -rf radium-$(VERSION)

install: all
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(PREFIX)/bin/radium)mkdir -p $(DESTDIR)$(PREFIX)/bin && \
		cp -f $(BIN) $(DESTDIR)$(PREFIX)/bin && \
		chmod 755 $(DESTDIR)$(PREFIX)/bin/radium
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(MANPREFIX)/man1/radium.1)mkdir -p $(DESTDIR)$(MANPREFIX)/man1 && \
		sed "s/VERSION/$(VERSION)/g" < $(DOCSDIR)/radium.1 > $(DESTDIR)$(MANPREFIX)/man1/radium.1 && \
		chmod 644 $(DESTDIR)$(MANPREFIX)/man1/radium.1
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(DATAPREFIX)/lua)rm -rf $(DESTDIR)$(DATAPREFIX)/lua && \
		mkdir -p $(DESTDIR)$(DATAPREFIX) && \
		cp -R $(LUADIR) $(DESTDIR)$(DATAPREFIX) && \
		chmod -R u=rwX,go=rX $(DESTDIR)$(DATAPREFIX)
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(DATAPREFIX)/init.lua)cp -f init.lua $(DESTDIR)$(DATAPREFIX) && \
		chmod 644 $(DESTDIR)$(DATAPREFIX)/init.lua
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(XSESSIONSPREFIX)/radium.desktop)mkdir -p $(DESTDIR)$(XSESSIONSPREFIX) && \
		cp -f radium.desktop $(DESTDIR)$(XSESSIONSPREFIX) && \
		chmod 644 $(DESTDIR)$(XSESSIONSPREFIX)/radium.desktop
	$(Q)$(call msg,INSTALL,$(GREEN),$(DESTDIR)$(ICONPREFIX)/radiumwm.svg)mkdir -p $(DESTDIR)$(ICONPREFIX) && \
		cp -f radiumwm.svg $(DESTDIR)$(ICONPREFIX) && \
		chmod 644 $(DESTDIR)$(ICONPREFIX)/radiumwm.svg

uninstall:
	$(Q)$(call msg,RM,$(RED),$(DESTDIR)$(PREFIX)/bin/radium)rm -f $(DESTDIR)$(PREFIX)/bin/radium
	$(Q)$(call msg,RM,$(RED),$(DESTDIR)$(MANPREFIX)/man1/radium.1)rm -f $(DESTDIR)$(MANPREFIX)/man1/radium.1
	$(Q)$(call msg,RM,$(RED),$(DESTDIR)$(DATAPREFIX))rm -rf $(DESTDIR)$(DATAPREFIX)
	$(Q)$(call msg,RM,$(RED),$(DESTDIR)$(XSESSIONSPREFIX)/radium.desktop)rm -f $(DESTDIR)$(XSESSIONSPREFIX)/radium.desktop
	$(Q)$(call msg,RM,$(RED),$(DESTDIR)$(ICONPREFIX)/radiumwm.svg)rm -f $(DESTDIR)$(ICONPREFIX)/radiumwm.svg

.PHONY: all clean dist install uninstall
