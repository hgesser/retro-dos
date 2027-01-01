// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// sleep.c: wait. Ctrl-C still works meanwhile

#include <netname.h>
#include <time.h>
#include <unistd.h>
#include "internal.h"

static void wait_micros(uint64_t wait)
{
    uint64_t start = net_micros();
    while (net_micros() - start < wait) bdos_call(0x0B, 0);     // is a key waiting?
}

int nanosleep(const struct timespec *t, struct timespec *rest)
{
    wait_micros(t->tv_sec * 1000000UL + t->tv_nsec / 1000);
    if (rest) rest->tv_sec = rest->tv_nsec = 0;
    return 0;
}

int usleep(unsigned micros)
{
    wait_micros(micros);
    return 0;
}

unsigned sleep(unsigned seconds)
{
    wait_micros(seconds * 1000000UL);
    return 0;
}
