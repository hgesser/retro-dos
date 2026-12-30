// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// clock.c: reads the clock. Separate from time.c, because programs without
// stdio.h need it, too

#include <time.h>
#include "internal.h"

// Days from 1970-01-01 to the date. Here the year starts in March, so that the
// leap day is at the end
long __days_from_date(long y, int m, int d)
{
    if (m <= 2) y--;
    long era = (y >= 0 ? y : y - 399) / 400;
    long year = y - era * 400;
    long day = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    return era * 146097 + year * 365 + year / 4 - year / 100 + day - 719468;
}

long __clock_now(void)              // hundredths since 1970
{
    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    return ((__days_from_date(t.year, t.month, t.day) * 24 + t.hour) * 3600
            + t.minute * 60 + t.second) * 100 + t.hundredth;
}

static long clock_start;

void __clock_init(void)
{
    clock_start = __clock_now();
}

clock_t clock(void)
{
    return __clock_now() - clock_start;
}
