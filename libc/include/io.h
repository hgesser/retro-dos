// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>

int unlink(const char *path);
int isatty(int handle);                     // 1 = keyboard or screen
int access(const char *path, int mode);     // 0 = exists, 2 = writable

// Files without a buffer, opened with open from fcntl.h
ssize_t read(int handle, void *buf, size_t n);
ssize_t write(int handle, const void *buf, size_t n);
off_t   lseek(int handle, off_t offset, int from);  // SEEK_... from stdio.h
int     close(int handle);
int     dup(int handle);                    // another one for the same file
int     dup2(int from, int to);             // to now refers to the same as from
int     fsync(int handle);                  // what was written is safe now

#ifdef __cplusplus
}
#endif
