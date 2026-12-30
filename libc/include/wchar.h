// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// wchar.h: in CP437 every character is one byte. A wchar_t contains exactly
// this byte, not Unicode
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

typedef unsigned wint_t;
typedef struct { int unused; } mbstate_t;
#define WEOF ((wint_t)-1)

size_t mbrtowc(wchar_t *dst, const char *s, size_t n, mbstate_t *state);
int    wcwidth(wchar_t c);

#ifdef __cplusplus
}
#endif
