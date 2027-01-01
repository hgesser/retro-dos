// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// realpath.c: full path of a file. In a file of its own like timeval.c

#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "internal.h"

char *realpath(const char *path, char *full)
{
    char found[PATH_SIZE];
    struct stat s;
    if (stat(path, &s) != 0) return 0;
    int64_t error = bdos_call2(0x60, (uint64_t)path, (uint64_t)found);
    if (error < 0) {
        __set_errno(error);
        return 0;
    }
    return full ? strcpy(full, found) : strdup(found);
}
