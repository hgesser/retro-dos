// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// dirent.c: read directories, based on findfirst and findnext

#include <dir.h>
#include <dirent.h>
#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct __dir {
    struct ffblk  found;
    int           more;             // found contains a name
    struct dirent entry;
};

DIR *opendir(const char *path)
{
    char pattern[MAXPATH + 4];
    size_t n = strlen(path);
    const char *between = n == 0 || strchr("\\/:", path[n - 1]) ? "" : "\\";
    if (snprintf(pattern, sizeof pattern, "%s%s*", path, between) >= MAXPATH) {
        errno = EINVAL;
        return 0;
    }
    DIR *d = malloc(sizeof *d);
    if (!d) return 0;
    // An empty root directory does not even have "." and ".."
    d->more = findfirst(pattern, &d->found, FA_DIREC | FA_HIDDEN) == 0;
    if (!d->more && access(path, 0) != 0) {
        free(d);
        return 0;
    }
    return d;
}

struct dirent *readdir(DIR *d)
{
    if (!d->more) return 0;
    strcpy(d->entry.d_name, d->found.ff_name);
    d->more = findnext(&d->found) == 0;
    return &d->entry;
}

int closedir(DIR *d)
{
    free(d);
    return 0;
}
