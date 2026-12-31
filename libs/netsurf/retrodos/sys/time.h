// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/time.h: the time in microseconds. It counts from the start of the system, NetSurf
// only looks at differences

#pragma once
#include <time.h>

struct timeval {
    time_t tv_sec;
    long   tv_usec;
};

int gettimeofday(struct timeval *tv, void *zone);
