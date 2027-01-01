# Retro-DOS
# build.mk: pdpmake comes from others, its warnings do not matter here
tools/make/%.o: CFLAGS += -w -std=gnu11
tools/make/retrodos.o: CFLAGS += -Wall -Wextra
