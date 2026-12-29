# Retro-DOS
# build.mk: was GW-BASIC über die üblichen Regeln hinaus braucht

# __MSDOS__ schaltet die Teile für Unix ab
tools/gwbasic/%.o: CFLAGS += -std=gnu11 -D__MSDOS__ -Wno-unused-parameter \
    -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-function \
    -Wno-unused-but-set-variable -Wno-maybe-uninitialized

DISK_FILES += $(wildcard tools/gwbasic/examples/*.bas)
