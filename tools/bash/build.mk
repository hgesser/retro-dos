# Retro-DOS
# build.mk: the shell Bash. Its files are in libs/bash, see libs/README.md

BASH_DIR = libs/bash

# The files with _loop and _keymap are read by others with #include
BASH_OBJS := $(patsubst %.c,%.o,$(filter-out %/mksignames.c %_loop.c %_keymap.c, \
    $(wildcard $(BASH_DIR)/src/*.c $(BASH_DIR)/src/builtins/*.c $(BASH_DIR)/src/lib/*/*.c \
               $(BASH_DIR)/src/support/*.c $(BASH_DIR)/retrodos/*.c)))

# The headers in retrodos/ take the place of what configure writes elsewhere
$(BASH_DIR)/%.o: CC += -I$(BASH_DIR)/retrodos $(addprefix -I$(BASH_DIR)/src/,. include lib builtins)
$(BASH_DIR)/%.o: CFLAGS += -std=gnu17 -DHAVE_CONFIG_H -DSHELL -DMSDOS -DDJGPP \
    -ffunction-sections -fdata-sections -include $(BASH_DIR)/retrodos/unix.h

# main() in unix.c calls the one of Bash
$(BASH_DIR)/src/shell.o: CFLAGS += -Dmain=bash_main

# The file with the history has lines as in DOS
$(BASH_DIR)/src/lib/readline/histfile.o: CFLAGS += -Dwrite=bash_write_text -Drename=bash_rename

# These files are not ours to correct
$(BASH_DIR)/src/%.o: CFLAGS += -w

tools/bash/bash.elf: LINK_FLAGS = --gc-sections
tools/bash/bash.elf: $(BASH_OBJS)

UNIX_TOOLS += bash
UNIX_LINKS += sh=bash

CLEAN_FILES += $(BASH_OBJS) $(BASH_OBJS:.o=.d)
-include $(BASH_OBJS:.o=.d)
