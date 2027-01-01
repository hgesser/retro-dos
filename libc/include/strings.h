// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// strings.h: more functions for strings, from BSD

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <string.h>

#define bzero(s, n)        memset(s, 0, n)
#define bcopy(src, dst, n) memmove(dst, src, n)
#define bcmp(a, b, n)      memcmp(a, b, n)
#define index(s, c)        strchr(s, c)
#define rindex(s, c)       strrchr(s, c)

#ifdef __cplusplus
}
#endif
