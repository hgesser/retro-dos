// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// wctype.h: kind of a character. Unlike in ctype.h, iswprint and iswgraph cover
// the whole character set, so also umlauts
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <wchar.h>

typedef int wctype_t;

int iswalnum(wint_t c);
int iswalpha(wint_t c);
int iswblank(wint_t c);
int iswcntrl(wint_t c);
int iswdigit(wint_t c);
int iswgraph(wint_t c);
int iswlower(wint_t c);
int iswprint(wint_t c);
int iswpunct(wint_t c);
int iswspace(wint_t c);
int iswupper(wint_t c);
int iswxdigit(wint_t c);

wint_t   towlower(wint_t c);
wint_t   towupper(wint_t c);
wctype_t wctype(const char *name);          // "alpha", "digit" and so on
int      iswctype(wint_t c, wctype_t type);

#ifdef __cplusplus
}
#endif
