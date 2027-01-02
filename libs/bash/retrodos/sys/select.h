/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   sys/select.h: wait for a key, for the timeout of "read" */
#pragma once
#include <sys/time.h>
typedef unsigned long fd_set;
#define FD_SETSIZE 64
#define FD_ZERO(s)     (*(s) = 0)
#define FD_SET(n, s)   (*(s) |= 1UL << (n))
#define FD_CLR(n, s)   (*(s) &= ~(1UL << (n)))
#define FD_ISSET(n, s) (*(s) >> (n) & 1)
int select(int n, fd_set *in, fd_set *out, fd_set *errors, struct timeval *wait);
