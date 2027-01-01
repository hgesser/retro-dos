// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// glob.c: file names that match a pattern

#include <dir.h>
#include <glob.h>
#include <stdlib.h>
#include <string.h>

static int add(glob_t *g, const char *dir, size_t length, const char *name)
{
    char **more = realloc(g->gl_pathv, (g->gl_pathc + 2) * sizeof *more);
    if (!more) return -1;
    g->gl_pathv = more;
    char *path = malloc(length + strlen(name) + 1);
    if (!path) return -1;
    memcpy(path, dir, length);
    strcpy(path + length, name);
    more[g->gl_pathc++] = path;
    more[g->gl_pathc] = 0;
    return 0;
}

static int compare(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

int glob(const char *pattern, int flags, int (*error)(const char *, int), glob_t *g)
{
    struct ffblk f;
    size_t length = 0;
    (void)error;
    if (!(flags & GLOB_APPEND)) {
        g->gl_pathc = 0;
        g->gl_pathv = 0;
    }
    size_t before = g->gl_pathc;
    for (size_t i = 0; pattern[i]; i++)
        if (strchr("\\/:", pattern[i])) length = i + 1;

    if (strpbrk(pattern, "*?")) {
        int found = findfirst(pattern, &f, FA_DIREC);
        for (; found == 0; found = findnext(&f)) {
            if (f.ff_name[0] == '.' && pattern[length] != '.') continue;
            if (add(g, pattern, length, f.ff_name) != 0) return GLOB_NOSPACE;
        }
        qsort(g->gl_pathv + before, g->gl_pathc - before, sizeof *g->gl_pathv, compare);
    } else if (bdos_call(0x43, (uint64_t)pattern) <= 0xFFFF) {      // it exists
        if (add(g, pattern, length, pattern + length) != 0) return GLOB_NOSPACE;
    }
    if (g->gl_pathc > before) return 0;
    if (!(flags & GLOB_NOCHECK)) return GLOB_NOMATCH;
    return add(g, pattern, length, pattern + length) == 0 ? 0 : GLOB_NOSPACE;
}

void globfree(glob_t *g)
{
    for (size_t i = 0; i < g->gl_pathc; i++) free(g->gl_pathv[i]);
    free(g->gl_pathv);
    g->gl_pathc = 0;
    g->gl_pathv = 0;
}
