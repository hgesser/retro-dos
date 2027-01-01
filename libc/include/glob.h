// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// glob.h: file names that match a pattern such as src\*.c

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

typedef struct {
    size_t gl_pathc;                // number of names
    char **gl_pathv;
    size_t gl_offs;                 // not used
} glob_t;

#define GLOB_ERR     1              // these have no effect
#define GLOB_MARK    2
#define GLOB_NOSORT  4
#define GLOB_NOCHECK 8              // no match: return the pattern itself
#define GLOB_APPEND  16             // add to the names that are there already

#define GLOB_NOSPACE 1
#define GLOB_ABORTED 2
#define GLOB_NOMATCH 3

// Only knows * and ?, and only in the last part of the path. The names are sorted
int  glob(const char *pattern, int flags, int (*error)(const char *, int), glob_t *g);
void globfree(glob_t *g);

#ifdef __cplusplus
}
#endif
