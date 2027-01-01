// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// signal.c: see signal.h

#include <errno.h>
#include <signal.h>
#include <stdlib.h>
#include "internal.h"

static __signal_handler handlers[32];

__signal_handler signal(int number, __signal_handler handler)
{
    if (number < 1 || number >= 32) {
        errno = EINVAL;
        return SIG_ERR;
    }
    if (number == SIGINT && handler != SIG_DFL) {
        if (handler != SIG_IGN) {
            errno = ENOSYS;
            return SIG_ERR;
        }
        bdos_call(0x33, BREAK_HANDLE);
    }
    __signal_handler old = handlers[number];
    handlers[number] = handler;
    return old;
}

int raise(int number)
{
    if (number < 1 || number >= 32) return -1;
    __signal_handler handler = handlers[number];
    if (handler == SIG_IGN) return 0;
    if (handler == SIG_DFL) _exit(128 + number);
    handlers[number] = SIG_DFL;
    handler(number);
    return 0;
}
