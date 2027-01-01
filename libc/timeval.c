// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// timeval.c: the time as Unix programs want it. In a file of its own, because some ported
// programs have their own function

#include <sys/time.h>
#include "internal.h"

int gettimeofday(struct timeval *t, void *zone)
{
    (void)zone;
    long now = __clock_now();
    t->tv_sec  = now / 100;
    t->tv_usec = now % 100 * 10000;
    return 0;
}
