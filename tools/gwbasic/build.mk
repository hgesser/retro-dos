# Retro-DOS
# build.mk: what GW-BASIC needs beyond the usual rules

# __MSDOS__ turns off the parts for Unix
tools/gwbasic/%.o: CFLAGS += -std=gnu11 -D__MSDOS__ -Wno-unused-parameter \
    -Wno-sign-compare -Wno-missing-field-initializers -Wno-unused-function \
    -Wno-unused-but-set-variable -Wno-maybe-uninitialized

tools/gwbasic/graphics.o: fonts/font8x8-cp437.raw

DISK_FILES += $(wildcard tools/gwbasic/examples/*.bas)
