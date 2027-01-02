# Retro-DOS
# build.mk: the Unix commands of BusyBox. Its files are in libs/busybox, see libs/README.md

BUSYBOX_DIR = libs/busybox

# Others read the two files with #include
BUSYBOX_OBJS := $(patsubst %.c,%.o,$(filter-out %/od_bloaty.c %/xatonum_template.c, \
    $(wildcard $(BUSYBOX_DIR)/src/*/*.c $(BUSYBOX_DIR)/src/*/*/*.c $(BUSYBOX_DIR)/retrodos/*.c)))

# The headers in retrodos/ take the place of those that Unix has
$(BUSYBOX_DIR)/%.o: CC += -I$(BUSYBOX_DIR)/retrodos -I$(BUSYBOX_DIR)/src/include -I$(BUSYBOX_DIR)/src/libbb
$(BUSYBOX_DIR)/%.o: CFLAGS += -std=gnu17 -D_GNU_SOURCE -ffunction-sections -fdata-sections \
    -include $(BUSYBOX_DIR)/retrodos/unix.h

# These files are not ours to correct
$(BUSYBOX_DIR)/src/%.o: CFLAGS += -w -include $(BUSYBOX_DIR)/src/include/autoconf.h \
    -DBB_VER='"1.36.1"' -DBB_EXTRA_VERSION='""'

# main() in unix.c calls the one of BusyBox
$(BUSYBOX_DIR)/src/libbb/appletlib.o: CFLAGS += -Dmain=busybox_start

tools/busybox/busybox.elf: LINK_FLAGS = --gc-sections
tools/busybox/busybox.elf: $(BUSYBOX_OBJS)

UNIX_TOOLS += busybox

# For every command a link to busybox.com, see kernel/program.h
UNIX_LINKS += $(foreach c,$(shell cat $(BUSYBOX_DIR)/commands.txt),$(c)=busybox)

CLEAN_FILES += $(BUSYBOX_OBJS) $(BUSYBOX_OBJS:.o=.d)
-include $(BUSYBOX_OBJS:.o=.d)
