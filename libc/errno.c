// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// errno.c: error numbers and messages

#include <errno.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

int errno = 0;

int __set_errno(int64_t error)
{
    switch (error) {
        case ERR_NOT_FOUND:
        case ERR_PATH:      errno = ENOENT;     break;
        case ERR_DRIVE:     errno = ENODEV;     break;
        case ERR_TOO_MANY:  errno = EMFILE;     break;
        case ERR_NOT_EMPTY: errno = ENOTEMPTY;  break;
        case ERR_CURRENT:
        case ERR_ACCESS:    errno = EACCES;     break;
        case ERR_HANDLE:    errno = EBADF;      break;
        case ERR_SEEK:
        case ERR_NAME:
        case ERR_INVALID:   errno = EINVAL;     break;
        case ERR_FORMAT:
        case ERR_FOREIGN:
        case ERR_VERSION:   errno = ENOEXEC;    break;
        case ERR_MEMORY:    errno = ENOMEM;     break;
        case ERR_FULL:      errno = ENOSPC;     break;
        case ERR_EXISTS:    errno = EEXIST;     break;
        case ERR_BROKEN:    errno = EPIPE;      break;
        case ERR_BREAK:     errno = EINTR;      break;
        case ERR_DEVICE:    errno = EXDEV;      break;
        default:            errno = EIO;
    }
    return -1;
}

char *strerror(int error)
{
    switch (error) {
        case 0:         return _("No error");
        case ENOENT:    return _("File not found");
        case EIO:       return _("Input/output error");
        case EBADF:     return _("File is not open");
        case ENOEXEC:   return _("Not a program for this Retro-DOS");
        case ENOMEM:    return _("Not enough memory");
        case EACCES:    return _("Access denied");
        case EEXIST:    return _("Name already exists");
        case EXDEV:     return _("Different drives");
        case ENODEV:    return _("Drive not found");
        case EINTR:     return _("Interrupted");
        case ENOTTY:    return _("Not the keyboard or screen");
        case ECHILD:    return _("No child process");
        case EPIPE:     return _("Nobody reads from the pipe");
        case ESPIPE:    return _("A pipe has no position");
        case ESRCH:     return _("No such process");
        case EINVAL:    return _("Invalid argument");
        case EMFILE:    return _("Too many open files");
        case ENOSPC:    return _("Disk full");
        case ENOTEMPTY: return _("Directory is not empty");
        case EISDIR:    return _("Is a directory");
        case ENOTDIR:   return _("Is not a directory");
        case ENOSYS:    return _("Not supported here");
        case EDOM:      return _("Value not allowed");
        case ERANGE:    return _("Number too large");
    }
    return _("Unknown error");
}

void perror(const char *s)
{
    int error = errno;
    if (s && *s) fprintf(stderr, "%s: ", s);
    fprintf(stderr, "%s\n", strerror(error));
}

void __assert_fail(const char *text, const char *file, int line)
{
    fprintf(stderr, _("%s:%d: assert(%s) failed\n"), file, line, text);
    abort();
}
