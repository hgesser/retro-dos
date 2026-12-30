// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// regex.h: regular expressions. The layout must match libc/regex
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

typedef long regoff_t;

typedef struct {
    size_t re_nsub;                 // number of parentheses
    void  *__opaque, *__padding[4];
    size_t __nsub2;
    char   __padding2;
} regex_t;

typedef struct {
    regoff_t rm_so, rm_eo;          // start and end, -1 = nothing
} regmatch_t;

#define REG_EXTENDED 1              // for regcomp
#define REG_ICASE    2
#define REG_NEWLINE  4
#define REG_NOSUB    8
#define REG_NOTBOL   1              // for regexec
#define REG_NOTEOL   2

#define REG_OK       0
#define REG_NOMATCH  1
#define REG_BADPAT   2
#define REG_ECOLLATE 3
#define REG_ECTYPE   4
#define REG_EESCAPE  5
#define REG_ESUBREG  6
#define REG_EBRACK   7
#define REG_EPAREN   8
#define REG_EBRACE   9
#define REG_BADBR    10
#define REG_ERANGE   11
#define REG_ESPACE   12
#define REG_BADRPT   13

int    regcomp(regex_t *r, const char *pattern, int flags);
int    regexec(const regex_t *r, const char *s, size_t count,
               regmatch_t *matches, int flags);
void   regfree(regex_t *r);
size_t regerror(int error, const regex_t *r, char *buf, size_t size);

#ifdef __cplusplus
}
#endif
