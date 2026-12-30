# Retro-DOS
# SPDX-License-Identifier: GPL-2.0-or-later
# build.mk: what the x86 emulator needs beyond the usual rules

# The memory of the x86 program is full of words at odd addresses
tools/x86/%.o: CFLAGS += -mno-strict-align
tools/x86/cpu.o: CFLAGS += -O3
