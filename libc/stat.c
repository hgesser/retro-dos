// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// stat.c: size, time and kind of a file

#include <dir.h>
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include "internal.h"

int stat(const char *path, struct stat *s)
{
    memset(s, 0, sizeof *s);
    if (stricmp(path, "con") == 0 || stricmp(path, "nul") == 0) {
        s->st_mode = S_IFCHR;
        return 0;
    }
    int64_t attr = bdos_call(0x43, (uint64_t)path);
    if (attr < 0) return __set_errno(attr);
    if (strpbrk(path, "*?")) return __set_errno(ERR_NOT_FOUND);
    s->st_mode = attr & FA_DIREC ? S_IFDIR : S_IFREG;
    struct ffblk f;
    if (findfirst(path, &f, FA_DIREC | FA_HIDDEN) == 0) {
        struct tm t = {
            .tm_year = (f.ff_fdate >> 9) + 80, .tm_mon = (f.ff_fdate >> 5 & 15) - 1,
            .tm_mday = f.ff_fdate & 31,        .tm_hour = f.ff_ftime >> 11,
            .tm_min  = f.ff_ftime >> 5 & 63,   .tm_sec = (f.ff_ftime & 31) * 2,
        };
        if (!S_ISDIR(s->st_mode)) s->st_size = f.ff_fsize;
        s->st_mtime = mktime(&t);
    }
    return 0;
}
