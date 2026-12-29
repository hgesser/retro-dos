# Retro-DOS
# build.mk: what the commander needs beyond the usual rules

tools/nc/%.o: CFLAGS += -DNCN_I18N -Ilibc -Wno-format-truncation -Wno-unused-parameter

# lang_en.inc is generated from lang_en.txt of NCN, see README.md
tools/nc/lang.o: tools/nc/lang_en.inc tools/nc/lang_en_retrodos.inc

DISK_FILES += tools/nc/ncn.mnu tools/nc/ncn.ext tools/nc/tools.mnu
