// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// stdlib.h: only for macOS and Linux. That of the system, and the functions known from DOS

#include_next <stdlib.h>
#ifndef RETRODOS_STDLIB_H
#define RETRODOS_STDLIB_H

static inline char *ultoa(unsigned long n, char *buf, int base)
{
    char digits[65], *p = digits + 64, *to = buf;
    *p = 0;
    do {
        *--p = "0123456789abcdefghijklmnopqrstuvwxyz"[n % base];
    } while (n /= base);
    while ((*to++ = *p++)) { }
    return buf;
}

static inline char *ltoa(long n, char *buf, int base)
{
    if (n >= 0 || base != 10) return ultoa(n, buf, base);
    *buf = '-';
    ultoa(-(unsigned long)n, buf + 1, base);
    return buf;
}

static inline char *itoa(int n, char *buf, int base)
{
    return base == 10 ? ltoa(n, buf, base) : ultoa((unsigned)n, buf, base);
}
#endif
