// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <time.h>

struct timeval {
    time_t tv_sec;
    long   tv_usec;
};

int gettimeofday(struct timeval *t, void *zone);    // accurate to 10 ms

#ifdef __cplusplus
}
#endif
