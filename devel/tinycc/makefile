# makefile: TCC compiles itself, on Retro-DOS
#     make              creates new\tcc.com and new\lib\libtcc1.a
#     make again        the new compiler creates itself once more, in again\. It has to be the
#                       same file
# main.c reads all other sources with #include, so there is only one to compile

CFLAGS  = -I.
SOURCES = tcc.h config.h libtcc.c libtcc.h tccpp.c tccgen.c tccdbg.c tccasm.c tccelf.c tccrun.c \
          tccretro.c tcctools.c tcc.c arm64-gen.c arm64-link.c arm64-asm.c arm64-tok.h tcctok.h \
          elf.h dwarf.h stab.h stab.def
OBJECTS = lib/lib-arm64.o lib/builtin.o lib/stdatomic.o lib/atomic.o lib/alloca.o

all: new/tcc.com new/lib/libtcc1.a

new/tcc.com: main.c $(SOURCES)
	mkdir -p new
	$(CC) $(CFLAGS) main.c -o $@

new/lib/libtcc1.a: $(OBJECTS)
	mkdir -p new/lib
	rm -f $@
	$(AR) rcs $@ $(OBJECTS)

# -B says where headers and libraries are, otherwise they are expected beside tcc.com
again: all
	mkdir -p again
	new/tcc -B$(TCCDIR) $(CFLAGS) main.c -o again/tcc.com
TCCDIR = a:/dos/devel

clean:
	rm -f $(OBJECTS) new/tcc.com new/lib/libtcc1.a again/tcc.com

.PHONY: all again clean
