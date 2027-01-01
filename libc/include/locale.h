// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// locale.h: there is only one setting, "C"
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define LC_ALL     0
#define LC_COLLATE 1
#define LC_CTYPE   2
#define LC_NUMERIC 4
#define LC_TIME    5

static inline char *setlocale(int, const char *)
{
    return (char *)"C";
}

struct lconv {
    char *decimal_point, *thousands_sep, *grouping;
};
static inline struct lconv *localeconv(void)
{
    static struct lconv c = { (char *)".", (char *)"", (char *)"" };
    return &c;
}

#ifdef __cplusplus
}
#endif
