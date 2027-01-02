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

#define O_NONBLOCK 0                // nothing ever waits except for the keyboard
#define O_CLOEXEC  0
#define O_NOCTTY   0

// Other programs only get the handles 0 to 2, so FD_CLOEXEC is always set for the others
#define F_DUPFD 0                   // a second handle, the first free one from the third
#define F_GETFD 1                   // parameter on
#define F_SETFD 2                   // no effect
#define F_GETFL 3                   // always O_RDWR
#define F_SETFL 4                   // no effect
#define F_DUPFD_CLOEXEC 1030
#define FD_CLOEXEC 1
int fcntl(int handle, int what, ...);

int open(const char *path, int flags, ...);

#ifdef __cplusplus
}
#endif
