// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// internal.h: what the files of the library share

#pragma once
#include <stddef.h>
#include <stdint.h>
#include "bdos.h"

int  __set_errno(int64_t error);    // translate BDOS errors, returns -1

// Ctrl-C, see signal.c. Was it pressed, and the program has a handler? Then run that.
// 0 = no, 1 = yes, and the call goes on, -1 = it fails with EINTR. reading: with SIG_IGN, too
int  __check_break(int reading);
void __break_is_key(int is_key);
int64_t __read(int handle, void *buf, size_t size);     // or ERR_..., see termios.c

void __heap_init(char *start, char *end);
void __stdio_close(void);           // at program end
void __clock_init(void);
long __clock_now(void);             // hundredths of a second since 1970
long __days_from_date(long y, int m, int d);    // from 1970-01-01

// Floating-point numbers, see float.c
#define FLOAT_DIGITS 820
int  __float_digits(double x, char *digits, int *exponent);
int  __round_digits(char *digits, int len, int count, int *exponent);
