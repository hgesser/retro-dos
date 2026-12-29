# Retro-DOS
# build.mk: what FreeDOS EDIT needs beyond the usual rules

# Older C, and the texts in the source code are already CP437
tools/edit/%.o: CFLAGS += -std=gnu11 -fexec-charset=UTF-8 -fno-strict-aliasing \
    -Wno-unused-parameter -Wno-sign-compare -Wno-parentheses -Wno-pointer-sign \
    -Wno-missing-field-initializers -Wno-implicit-fallthrough \
    -Wno-old-style-declaration -Wno-empty-body -Wno-misleading-indentation \
    -Wno-compare-distinct-pointer-types -Wno-address

# Two programs that run on the Mac pack the help
HELP = tools/edit/help
HELP_CC = $(HOST_CC) -w -DNOGLOBALARGV -Itools/edit

$(HELP)/huffc: $(HELP)/huffc.c $(HELP)/htree.c tools/edit/htree.h
	$(HELP_CC) $(HELP)/huffc.c $(HELP)/htree.c -o $@

$(HELP)/fixhelp: $(HELP)/fixhelp.c tools/edit/decomp.c tools/edit/htree.h \
                 tools/edit/helpbox.h
	$(HELP_CC) $(HELP)/fixhelp.c tools/edit/decomp.c -o $@

tools/edit/edit.hlp: $(HELP)/edit.txt $(HELP)/huffc $(HELP)/fixhelp
	$(HELP)/huffc $< $@
	cd tools/edit && help/fixhelp edit

all: tools/edit/edit.hlp
DISK_FILES  += tools/edit/edit.hlp
CLEAN_FILES += tools/edit/edit.hlp $(HELP)/huffc $(HELP)/fixhelp
