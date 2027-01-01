// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// longdouble.c: numbers with 128 bits. The processor cannot calculate with them, the
// functions for that are in libtcc1.a and in libgcc.a. So only programs that use them
// need one of these

#include <math.h>
#include <stdint.h>
#include <stdlib.h>

// Only as accurate as a double
long double strtold(const char *s, char **end)
{
    return strtod(s, end);
}

static long double power_of_2(int n)
{
    union { struct { uint64_t low, high; }; long double value; } u;
    u.low  = 0;
    u.high = (uint64_t)(n + 16383) << 48;
    return u.value;
}

long double ldexpl(long double x, int n)
{
    for (; n > 16383; n -= 16383) {
        x *= power_of_2(16383);
        if (n > 50000) n = 50000;           // infinite anyway
    }
    for (; n < -16382; n += 16382) {
        x *= power_of_2(-16382);
        if (n < -50000) n = -50000;
    }
    return x * power_of_2(n);
}
