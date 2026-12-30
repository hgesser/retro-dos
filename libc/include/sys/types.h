// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/types.h: types that Unix programs look for here
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>
#include <time.h>

typedef long off_t;
typedef long ssize_t;
typedef unsigned mode_t;
typedef int  pid_t;

#ifdef __cplusplus
}
#endif
