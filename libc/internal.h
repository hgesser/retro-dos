// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// internal.h: what the files of the library share

#pragma once
#include <stdint.h>
#include "bdos.h"

int  __set_errno(int64_t error);    // translate BDOS errors, returns -1
void __heap_init(char *start, char *end);
void __stdio_close(void);           // at program end
void __clock_init(void);
long __clock_now(void);             // hundredths of a second since 1970
long __days_from_date(long y, int m, int d);    // from 1970-01-01

// Floating-point numbers, see float.c
#define FLOAT_DIGITS 820
int  __float_digits(double x, char *digits, int *exponent);
int  __round_digits(char *digits, int len, int count, int *exponent);
