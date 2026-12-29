# Retro-DOS
# build.mk: was FreeDOS EDIT über die üblichen Regeln hinaus braucht

# Älteres C, und die Texte im Quellcode sind schon CP437
tools/edit/%.o: CFLAGS += -std=gnu11 -fexec-charset=UTF-8 -fno-strict-aliasing \
    -Wno-unused-parameter -Wno-sign-compare -Wno-parentheses -Wno-pointer-sign \
    -Wno-missing-field-initializers -Wno-implicit-fallthrough \
    -Wno-old-style-declaration -Wno-empty-body -Wno-misleading-indentation \
    -Wno-compare-distinct-pointer-types -Wno-address

# Die Hilfe packen zwei Programme, die auf dem Mac laufen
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
