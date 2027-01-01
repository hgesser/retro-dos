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

#define PRId8  "d"
#define PRIu8  "u"
#define PRIx8  "x"
#define PRId16 "d"
#define PRIu16 "u"
#define PRIx16 "x"
#define PRIi32 "i"
#define PRIi64 "li"
#define PRIo32 "o"
#define PRIo64 "lo"
#define PRIdMAX "ld"
#define PRIuMAX "lu"
#define PRIxMAX "lx"
#define PRIdPTR "ld"
#define PRIuPTR "lu"
#define PRIxPTR "lx"
#define SCNd32 "d"
#define SCNu32 "u"
#define SCNx32 "x"
#define SCNd64 "ld"
#define SCNu64 "lu"
#define SCNx64 "lx"

#include <stdlib.h>
#define strtoimax(s, end, base) ((intmax_t)strtol(s, end, base))
#define strtoumax(s, end, base) ((uintmax_t)strtoul(s, end, base))
#define imaxabs(n)              ((intmax_t)labs(n))

#ifdef __cplusplus
}
#endif
