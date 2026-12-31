# Retro-DOS
# build.mk: ssh, scp, ssh-keygen and sshd. They are Dropbear, its files are in libs/dropbear, see
# libs/README.md

DB = libs/dropbear

# aes_tab.c is only read by aes.c. The linker leaves out what a program does not need
DB_OBJS := $(patsubst %.c,%.o,$(filter-out %/aes_tab.c,$(shell find $(DB) -name '*.c')))
DB_SCP  = $(DB)/src/scp.o $(DB)/src/scpmisc.o $(DB)/src/progressmeter.o $(DB)/retrodos/scp.o

# The headers in retrodos/ have to come before those of the C library
$(DB)/%.o tools/ssh-keygen/%.o tools/sshd/%.o: CC += -I$(DB)/retrodos
$(DB)/%.o tools/ssh-keygen/%.o tools/sshd/%.o: CFLAGS += -std=gnu11 -DLOCALOPTIONS_H_EXISTS \
    -DDROPBEAR_MULTI -DPROGRESS_METER -I$(DB)/src -I$(DB)/libtomcrypt/src/headers \
    -I$(DB)/libtommath
$(DB)/%.o: CFLAGS += $(if $(filter $(DB)/src/scp.o,$@),-DDBMULTI_scp,-DDBMULTI_dbclient)
$(DB)/libtom%.o: CFLAGS += -DLTC_SOURCE

# These files are not ours to correct
$(DB)/src/%.o $(DB)/libtom%.o: CFLAGS += -w
tools/ssh-keygen/%.o tools/sshd/%.o: CFLAGS += -Wno-unused-parameter

# These functions first go to those with __wrap_ in front of their names, in
# retrodos/unix.c, process.c and keyfile.c
DB_WRAP = read write close open fopen mkdir access isatty getenv strerror exit _exit \
          readhostkey
DB_ELF  = tools/ssh/ssh.elf tools/scp/scp.elf tools/ssh-keygen/ssh-keygen.elf \
          tools/sshd/sshd.elf
$(DB_ELF): LINK_FLAGS = $(DB_WRAP:%=--wrap=%) --gc-sections
$(DB_ELF): $(filter-out $(DB_SCP),$(DB_OBJS))
tools/scp/scp.elf: $(DB_SCP)

CLEAN_FILES += $(DB_OBJS) $(DB_OBJS:.o=.d)
-include $(DB_OBJS:.o=.d)
