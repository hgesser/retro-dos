# Retro-DOS
# build.mk: the C compiler TCC and everything else for \dos\devel. TCC is in libs/tinycc, see
# libs/README.md and devel/README.md

TCC = libs/tinycc

tools/tcc/%.o: CFLAGS += -std=gnu11 -fexec-charset=UTF-8 -w -I$(TCC)

# What TCC programs need for numbers with 128 bits, __builtin_clz() and the like. TCC
# itself needs it, too
TCC1_OBJS = $(addprefix $(TCC)/lib/,lib-arm64.o builtin.o stdatomic.o atomic.o alloca.o)
$(TCC)/lib/%.o: CFLAGS += -w
$(TCC)/libtcc1.a: $(TCC1_OBJS)
	rm -f $@
	$(AR) rcs $@ $^
tools/tcc/tcc.elf: $(TCC)/libtcc1.a

# The same compiler for the Mac. It creates programs for Retro-DOS and uses the same
# headers and libraries
MAC_TCC = devel/mac/tcc
$(MAC_TCC): tools/tcc/main.c kernel/cp437.c $(wildcard $(TCC)/*.c $(TCC)/*.h)
	@mkdir -p $(@D)
	$(HOST_CC) -O2 -w -I$(TCC) -Ikernel '-DCONFIG_TCCDIR="$(CURDIR)/$(DEVEL_DIR)"' \
	    tools/tcc/main.c kernel/cp437.c -o $@

# devel/disk is what becomes \dos\devel
DEVEL_DIR     = devel/disk
DEVEL_HEADERS = $(wildcard $(TCC)/include/*.h $(TCC)/retrodos/*.h libc/include/*.h) \
                $(addprefix kernel/,bdos.h devices.h image.h)
DEVEL_SYS     = $(wildcard libc/include/sys/*.h)
DEVEL_LIBS    = tools/crt0.o libc/libc.a $(TCC)/libtcc1.a
# memcpy() and others are used by the kernel, too, and so not in libc.a
DEVEL_MORE    = kernel/lib.o kernel/cp437.o
DEVEL_OTHER   = $(wildcard devel/*.bat)
DEVEL_SAMPLES = $(wildcard devel/examples/*.[ch] devel/examples/*.bat) devel/examples/makefile
DEVEL_TOOLS   = tools/tcc/tcc.com tools/make/make.com

# libm.a is empty: its functions are in libc.a, but makefiles from elsewhere have -lm
$(DEVEL_DIR)/done: $(DEVEL_HEADERS) $(DEVEL_SYS) $(DEVEL_LIBS) $(DEVEL_OTHER) $(DEVEL_SAMPLES) \
                   $(DEVEL_TOOLS) $(DEVEL_MORE) tools/tcc/build.mk
	rm -rf $(DEVEL_DIR)
	mkdir -p $(DEVEL_DIR)/include/sys $(DEVEL_DIR)/lib $(DEVEL_DIR)/examples
	cp $(DEVEL_HEADERS) $(DEVEL_DIR)/include/
	cp $(DEVEL_SYS) $(DEVEL_DIR)/include/sys/
	cp $(DEVEL_LIBS) $(DEVEL_DIR)/lib/
	$(AR) rsD $(DEVEL_DIR)/lib/libc.a $(DEVEL_MORE)
	$(AR) rcs $(DEVEL_DIR)/lib/libm.a
	aarch64-elf-strip -D --strip-debug $(DEVEL_DIR)/lib/crt0.o $(DEVEL_DIR)/lib/libc.a \
	    $(DEVEL_DIR)/lib/libtcc1.a
	$(if $(DEVEL_SAMPLES),cp $(DEVEL_SAMPLES) $(DEVEL_DIR)/examples/)
	cp $(DEVEL_TOOLS) $(DEVEL_OTHER) $(DEVEL_DIR)/
	touch $@

all: $(DEVEL_DIR)/done $(MAC_TCC)

# They go to \dos\devel instead of \dos
TOOL_FILES := $(filter-out $(DEVEL_TOOLS),$(TOOL_FILES))

CLEAN_FILES += $(SELF_DIR)/*.* $(SELF_DIR)/lib/*.* $(TCC1_OBJS) $(TCC1_OBJS:.o=.d) $(TCC)/libtcc1.a $(MAC_TCC)

# ---- The source of the compiler, for Retro-DOS ----

# "make tcc-source" creates devel/tinycc/source. Copied to a drive of the Pi, TCC can compile
# itself there, see devel/README.md
SELF_DIR = devel/tinycc/source
tcc-source: tools/tcc/build.mk
	rm -rf $(SELF_DIR)
	mkdir -p $(SELF_DIR)/lib
	cp $(TCC)/*.[ch] $(TCC)/*.def $(TCC)/COPYING $(TCC)/README $(TCC)/VERSION \
	    tools/tcc/main.c devel/tinycc/makefile $(SELF_DIR)/
	cp $(TCC)/lib/*.[cS] $(SELF_DIR)/lib/
.PHONY: tcc-source

# ---- The same sources as programs for the Mac ----

# devel/mac/cc is the compiler of the Mac, together with screen.h and keyboard.h. They work
# in the terminal there
HOST_DIR     = devel/mac
HOST_HEADERS = $(wildcard devel/unix/include/*.h) libc/include/screen.h libc/include/keyboard.h
HOST_SOURCES = libc/screen.c libc/keyboard.c libc/screentext.c devel/unix/terminal.c \
               kernel/cp437.c
$(HOST_DIR)/cc: devel/unix/cc.in devel/unix/bdos.h $(HOST_HEADERS) $(HOST_SOURCES) \
                kernel/cp437.h libc/internal.h
	rm -rf $(HOST_DIR)/include $(HOST_DIR)/lib
	mkdir -p $(HOST_DIR)/include $(HOST_DIR)/lib
	cp $(HOST_HEADERS) $(HOST_DIR)/include/
	for f in $(HOST_SOURCES); do \
	    $(HOST_CC) -O2 -Wall -Wno-deprecated-declarations -Idevel/unix -Ikernel \
	        -I$(HOST_DIR)/include -c $$f -o $(HOST_DIR)/lib/`basename $$f .c`.o || exit 1; \
	done
	ar rcs $(HOST_DIR)/lib/libretrodos.a $(HOST_DIR)/lib/*.o
	rm $(HOST_DIR)/lib/*.o
	cp devel/unix/cc.in $@
	chmod +x $@

all: $(HOST_DIR)/cc
CLEAN_FILES += $(HOST_DIR)/cc $(HOST_DIR)/include/*.h $(HOST_DIR)/lib/*.a
