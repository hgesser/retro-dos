// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// io.c: files without a buffer, directly through the BDOS

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <signal.h>
#include <stdarg.h>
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
    int64_t r = __read(handle, buf, n);
    return r < 0 ? __set_errno(r) : r;
}

ssize_t write(int handle, const void *buf, size_t n)
{
    int64_t r = bdos_call3(0x40, handle, (uint64_t)buf, n);
    __check_break(0);
    if (r == ERR_BROKEN) raise(SIGPIPE);
    if (r == 0 && n > 0) r = ERR_FULL;      // programs from Unix would try forever
    return r < 0 ? __set_errno(r) : r;
}

off_t lseek(int handle, off_t offset, int from)
{
    int64_t r = bdos_call3(0x42, handle, offset, from);
    if (r >= 0) return r;
    __set_errno(r);
    // A file always has a position, a pipe never
    if (r == ERR_SEEK && bdos_call3(0x42, handle, 0, SEEK_FROM_POS) == ERR_SEEK) errno = ESPIPE;
    return -1;
}

int close(int handle)
{
    int64_t r = bdos_call(0x3E, handle);
    return r < 0 ? __set_errno(r) : 0;
}

int dup(int handle)
{
    int64_t r = bdos_call2(0x45, handle, 0);
    return r < 0 ? __set_errno(r) : r;
}

int dup2(int from, int to)
{
    // 0 to 2 would be the console, not where they are redirected to
    int64_t file = from >= 0 && from <= 2 ? (int64_t)bdos_call2(0x46, -1, from) : from;
    if (from == to && file >= 0) return bdos_call2(0x46, -1, to) == (uint64_t)ERR_HANDLE
                                        ? __set_errno(ERR_HANDLE) : to;
    int64_t r = file < 0 ? ERR_HANDLE : (int64_t)bdos_call2(0x46, file, to);
    return r < 0 ? __set_errno(r) : to;
}

int fcntl(int handle, int what, ...)
{
    va_list args;
    va_start(args, what);
    int value = va_arg(args, int);
    va_end(args);
    if (bdos_call2(0x46, -1, handle) == (uint64_t)ERR_HANDLE) return __set_errno(ERR_HANDLE);
    switch (what) {
        case F_DUPFD:
        case F_DUPFD_CLOEXEC: {
            int64_t r = bdos_call2(0x45, handle, value);
            return r < 0 ? __set_errno(r) : r;
        }
        case F_GETFD: return handle > 2 ? FD_CLOEXEC : 0;
        case F_SETFD:
        case F_SETFL: return 0;
        case F_GETFL: return O_RDWR;
    }
    return __set_errno(ERR_INVALID);
}

int getdtablesize(void)
{
    return 64;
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
    if (here < 0 && errno == ESPIPE) {
        s->st_mode = S_IFIFO;
        return 0;
    }
    if (here < 0) return -1;
    s->st_mode = S_IFREG;
    s->st_size = lseek(handle, 0, SEEK_FROM_END);
    lseek(handle, here, SEEK_FROM_START);
    return 0;
}
