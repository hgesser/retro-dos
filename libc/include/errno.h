// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

extern int errno;

#define ENOENT  2       // file or path not found
#define ESRCH   3
#define EINTR   4       // Ctrl-C while reading, and there is a handler
#define EIO     5
#define ENOEXEC 8       // not a Retro-DOS program
#define EBADF   9
#define ECHILD  10      // no child to wait for
#define ENOMEM  12
#define EACCES  13
#define EEXIST  17
#define EXDEV   18      // different drive
#define ENODEV  19
#define EINVAL  22
#define EMFILE  24      // too many open files
#define ENOSPC  28
#define ENOTTY  25      // not the keyboard or screen
#define ESPIPE  29
#define EPIPE   32      // nobody reads from the pipe
#define EDOM    33
#define ERANGE  34
#define ENOSYS  38      // does not exist here
#define EFAULT  14
#define ENOTEMPTY 39    // directory is not empty

// Not from the system, for programs that need the names
#define EPERM        1
#define E2BIG        7
#define EAGAIN       11
#define EBUSY        16
#define ENOTDIR      20
#define EISDIR       21
#define ENAMETOOLONG 36
#define EOVERFLOW    75
#define EILSEQ       84

#ifdef __cplusplus
}
#endif
