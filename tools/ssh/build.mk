# Retro-DOS
# build.mk: the SSH client Dropbear. Its files are in libs/dropbear, see libs/README.md

DB = libs/dropbear

# aes_tab.c is only read by aes.c
DB_OBJS := $(patsubst %.c,%.o,$(filter-out %/aes_tab.c,$(shell find $(DB) -name '*.c')))

# The headers in retrodos/ have to come before those of the C library
$(DB)/%.o: CC += -I$(DB)/retrodos
$(DB)/%.o: CFLAGS += -std=gnu11 -DLOCALOPTIONS_H_EXISTS -DDROPBEAR_MULTI -DDBMULTI_dbclient \
    -I$(DB)/src -I$(DB)/libtomcrypt/src/headers -I$(DB)/libtommath
$(DB)/libtom%.o: CFLAGS += -DLTC_SOURCE

# These files are not ours to correct
$(DB)/src/%.o $(DB)/libtom%.o: CFLAGS += -w

# These functions first go to those with __wrap_ in front of their names, in
# retrodos/unix.c
DB_WRAP = read write close fopen mkdir getenv strerror
tools/ssh/ssh.elf: LINK_FLAGS = $(DB_WRAP:%=--wrap=%) --gc-sections
tools/ssh/ssh.elf: $(DB_OBJS)

CLEAN_FILES += $(DB_OBJS) $(DB_OBJS:.o=.d)
-include $(DB_OBJS:.o=.d)
