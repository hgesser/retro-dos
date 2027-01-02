// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// sleep.c: wait. Ctrl-C still works meanwhile

#include <errno.h>
#include <netname.h>
#include <time.h>
#include <unistd.h>
#include "internal.h"

// 0, or what is left because there was Ctrl-C and its handler
static uint64_t wait_micros(uint64_t wait)
{
    uint64_t start = net_micros(), passed;
    while ((passed = net_micros() - start) < wait) {
        bdos_call(0x0B, 0);             // is a key waiting?
        if (__check_break(0)) {
            errno = EINTR;
            return wait - passed;
        }
    }
    return 0;
}

int nanosleep(const struct timespec *t, struct timespec *rest)
{
    uint64_t left = wait_micros(t->tv_sec * 1000000UL + t->tv_nsec / 1000);
    if (rest) {
        rest->tv_sec  = left / 1000000;
        rest->tv_nsec = left % 1000000 * 1000;
    }
    return left ? -1 : 0;
}

int usleep(unsigned micros)
{
    return wait_micros(micros) ? -1 : 0;
}

unsigned sleep(unsigned seconds)
{
    return (wait_micros(seconds * 1000000UL) + 999999) / 1000000;
}
