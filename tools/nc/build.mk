# Retro-DOS
# build.mk: was der Commander über die üblichen Regeln hinaus braucht

tools/nc/%.o: CFLAGS += -DNCN_I18N -Ilibc -Wno-format-truncation -Wno-unused-parameter

# lang_en.inc ist aus lang_en.txt von NCN erzeugt, siehe README.md
tools/nc/lang.o: tools/nc/lang_en.inc tools/nc/lang_en_retrodos.inc

DISK_FILES += tools/nc/ncn.mnu tools/nc/ncn.ext tools/nc/tools.mnu
