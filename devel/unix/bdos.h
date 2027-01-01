// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bdos.h: only for macOS and Linux, so that screen.c and keyboard.c of the C library work
// there without changes. terminal.c has the few functions of the BDOS that they call

#pragma once
#include <stdint.h>
#include <time.h>

#define HANDLE_OUT   1
#define CTRL_C       3
#define BREAK_QUERY  0
#define BREAK_HANDLE 1
#define BREAK_CLEAR  2

uint64_t bdos_call3(uint64_t number, uint64_t a, uint64_t b, uint64_t c);
#define bdos_call(number, a)     bdos_call3(number, a, 0, 0)
#define bdos_call2(number, a, b) bdos_call3(number, a, b, 0)

// clock() of Retro-DOS: hundredths of a second that have passed, not computing time
long terminal_clock(void);
#define clock() terminal_clock()
