// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// io.c: files without a buffer, directly through the BDOS

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <string.h>
#include <sys/stat.h>
#include "internal.h"

int open(const char *path, int flags, ...)
{
    int64_t r = bdos_call2(0x3D, (uint64_t)path, flags & 3);
    if (r >= 0 && (flags & O_CREAT) && (flags & O_EXCL)) {
        bdos_call(0x3E, r);
        return __set_errno(ERR_EXISTS);
    }
    if (r >= 0 && (flags & O_TRUNC)) {
        bdos_call(0x3E, r);                 // creating it anew truncates it
        r = bdos_call2(0x3C, (uint64_t)path, 0);
    } else if (r == ERR_NOT_FOUND && (flags & O_CREAT)) {
        r = bdos_call2(0x3C, (uint64_t)path, 0);
    }
    if (r < 0) return __set_errno(r);
    if (flags & O_APPEND) lseek(r, 0, SEEK_FROM_END);
    return r;
}

ssize_t read(int handle, void *buf, size_t n)
{
    int64_t r = bdos_call3(0x3F, handle, (uint64_t)buf, n);
    return r < 0 ? __set_errno(r) : r;
}

ssize_t write(int handle, const void *buf, size_t n)
{
    int64_t r = bdos_call3(0x40, handle, (uint64_t)buf, n);
    return r < 0 ? __set_errno(r) : r;
}

off_t lseek(int handle, off_t offset, int from)
{
    int64_t r = bdos_call3(0x42, handle, offset, from);
    return r < 0 ? __set_errno(r) : r;
}

int close(int handle)
{
    int64_t r = bdos_call(0x3E, handle);
    return r < 0 ? __set_errno(r) : 0;
}

int fsync(int handle)
{
    int64_t r = bdos_call(0x68, handle);
    return r < 0 ? __set_errno(r) : 0;
}

// The BDOS does not tell the time of an open file, st_mtime stays 0
int fstat(int handle, struct stat *s)
{
    memset(s, 0, sizeof *s);
    s->st_mode = S_IFCHR;
    if (isatty(handle)) return 0;
    off_t here = lseek(handle, 0, SEEK_FROM_POS);
    if (here < 0 && errno == EINVAL) {      // a file always has a position
        s->st_mode = S_IFIFO;
        return 0;
    }
    if (here < 0) return -1;
    s->st_mode = S_IFREG;
    s->st_size = lseek(handle, 0, SEEK_FROM_END);
    lseek(handle, here, SEEK_FROM_START);
    return 0;
}
