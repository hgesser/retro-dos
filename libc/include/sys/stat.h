// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <time.h>

struct stat {
    unsigned st_mode;
    long     st_size;
    time_t   st_mtime;
};

#define S_IFMT  0170000
#define S_IFIFO 0010000             // a pipe
#define S_IFCHR 0020000             // keyboard and screen
#define S_IFDIR 0040000
#define S_IFREG 0100000
#define S_ISDIR(mode) (((mode) & S_IFMT) == S_IFDIR)
#define S_ISREG(mode) (((mode) & S_IFMT) == S_IFREG)
#define S_ISCHR(mode) (((mode) & S_IFMT) == S_IFCHR)
#define S_ISFIFO(mode) (((mode) & S_IFMT) == S_IFIFO)    // but | of COMMAND.COM uses a file

int stat(const char *path, struct stat *s);
int fstat(int handle, struct stat *s);      // without the time

#ifdef __cplusplus
}
#endif
