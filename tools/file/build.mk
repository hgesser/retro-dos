# Retro-DOS
# build.mk: was file über die üblichen Regeln hinaus braucht

# libs/magic/file.c ist das eigentliche Programm, main.c hier ruft es auf. Mit
# den HAVE_-Angaben gibt es Dateinamen mit Umlauten richtig aus
libs/magic/file.o: CFLAGS += -Dmain=file_main -DHAVE_WCHAR_H \
    -DHAVE_WCTYPE_H -DHAVE_MBRTOWC -DHAVE_WCWIDTH

# Die Regeln, woran man eine Datei erkennt, übersetzt ein Programm auf dem Mac
# in eine schnell lesbare Datei. Es ist file selbst, für den Mac gebaut. Was
# dort die C-Bibliothek schon hat, bleibt weg
MAGIC_SOURCES = $(filter-out $(addprefix libs/magic/,asctime_r.c ctime_r.c \
    gmtime_r.c localtime_r.c dprintf.c fmtcheck.c getline.c getopt_long.c \
    pread.c strcasestr.c strlcat.c strlcpy.c),$(wildcard libs/magic/*.c))
MAGIC_RULES   = $(wildcard libs/magic/magic/*)

tools/file/mkmagic: $(MAGIC_SOURCES) $(wildcard libs/magic/*.h)
	$(HOST_CC) -w -O2 -DHAVE_CONFIG_H -Ilibs/magic $(MAGIC_SOURCES) -o $@

tools/file/magic.mgc: tools/file/mkmagic $(MAGIC_RULES)
	cd tools/file && ./mkmagic -C -m ../../libs/magic/magic

all: tools/file/magic.mgc
DISK_FILES  += tools/file/magic.mgc
CLEAN_FILES += tools/file/magic.mgc tools/file/mkmagic
