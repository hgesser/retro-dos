// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// inttypes.h: printf formats for the types from stdint.h
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

#define PRId32 "d"
#define PRIu32 "u"
#define PRIx32 "x"
#define PRIX32 "X"
#define PRId64 "ld"
#define PRIu64 "lu"
#define PRIx64 "lx"
#define PRIX64 "lX"

#ifdef __cplusplus
}
#endif
