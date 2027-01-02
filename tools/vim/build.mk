# Retro-DOS
# build.mk: the editor Vim. Its files are in libs/vim, see libs/README.md

VIM = libs/vim

# regexp.c reads the other two with #include
VIM_OBJS := $(patsubst %.c,%.o,$(filter-out %/regexp_bt.c %/regexp_nfa.c, \
                $(wildcard $(VIM)/src/*.c $(VIM)/src/xdiff/*.c $(VIM)/retrodos/*.c)))

# auto/config.h in retrodos/ takes the place of what configure writes elsewhere
$(VIM)/%.o: CC += -I$(VIM)/retrodos
$(VIM)/%.o: CFLAGS += -std=gnu11 -DHAVE_CONFIG_H -ffunction-sections -fdata-sections \
    -I$(VIM)/src -I$(VIM)/src/proto -I$(VIM)/retrodos/auto

# main() in os_retrodos.c calls the one of Vim
$(VIM)/src/main.o: CFLAGS += -Dmain=vim_main

# These files are not ours to correct
$(VIM)/src/%.o: CFLAGS += -w

tools/vim/vim.elf: LINK_FLAGS = --gc-sections
tools/vim/vim.elf: $(VIM_OBJS) libs/netsurf/retrodos/iconv.o

# Both directories together become \dos\vim
VIM_DIRS = $(VIM)/runtime $(VIM)/disk

CLEAN_FILES += $(VIM_OBJS) $(VIM_OBJS:.o=.d)
-include $(VIM_OBJS:.o=.d)
