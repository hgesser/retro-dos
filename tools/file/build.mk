# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# build.mk: what file needs beyond the usual rules

# libs/magic/file.c is the actual program, main.c here calls it. The HAVE_
# definitions make it print file names with umlauts correctly
libs/magic/file.o: CFLAGS += -Dmain=file_main -DHAVE_WCHAR_H \
    -DHAVE_WCTYPE_H -DHAVE_MBRTOWC -DHAVE_WCWIDTH

# Unlike the one in libc, this getopt() also finds options after the file names. Its messages
# need our err.h
tools/file/file.elf: libs/magic/getopt_long.o
libs/magic/getopt_long.o: CFLAGS += -DHAVE_ERR_H

# The rules for recognizing files are compiled on the Mac into a file that can
# be read quickly. This is done by file itself, built for the Mac. What the C
# library already has there is left out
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
