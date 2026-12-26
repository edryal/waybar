all: menu-fix.so compile_flags.txt

menu-fix.so: menu-fix.c
	$(CC) -O2 -Wall -shared -fPIC -Wl,-z,nodelete -o $@ $< $$(pkg-config --cflags --libs gtk+-3.0)

# Tells clangd where the GTK headers are
compile_flags.txt:
	pkg-config --cflags gtk+-3.0 | tr ' ' '\n' > $@

.PHONY: all
