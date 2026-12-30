// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// fcntl.h: open files without a buffer, the rest is in io.h. Line ends are
// never converted here, so O_BINARY has no effect
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define O_RDONLY 0
#define O_WRONLY 1
#define O_RDWR   2
#define O_CREAT  0x0100
#define O_TRUNC  0x0200
#define O_EXCL   0x0400
#define O_APPEND 0x0800             // starts at the end
#define O_BINARY 0x8000

int open(const char *path, int flags, ...);

#ifdef __cplusplus
}
#endif
