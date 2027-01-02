// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// file.h: open files

#pragma once
#include <stdint.h>

// On errors all functions return a negative value (ERR_...)
int     file_open(const char *path, int mode);          // Handle
int     file_create(const char *path, int attr);        // new or truncated
int     file_delete(const char *path);
int     file_rename(const char *from, const char *to);  // also directories
int     file_set_attr(const char *path, int attr);      // also directories
int     dir_create(const char *path);
int     dir_delete(const char *path);                   // only empty ones
int     file_close(int handle);
int     file_commit(int handle);                        // the same, but it stays open
int     file_set_time(int handle, uint16_t date, uint16_t time);
int64_t file_read(int handle, void *buf, uint64_t n);   // bytes read
int64_t file_write(int handle, const void *buf, uint64_t n);
int64_t file_seek(int handle, int64_t offset, int from);    // new position

#define HANDLES 64              // of each program, 0 to 2 = input, output, errors

// Redirection: nr of the running program now refers to the same as handle. 0 to 2 as handle
// are the console. Returns the old assignment of nr, which can be given back as handle. With
// handle -1 only that
int     file_redirect(int handle, int nr);
int     file_duplicate(int handle, int from);   // a second handle, at least from
int     file_is_console(int handle);
void    file_inherit(unsigned level);           // take over from the caller

// A pipe: what goes into handles[1] comes out of handles[0]. It is only in memory. Nobody
// else runs while the program reads, so an empty pipe is at its end
int     file_pipe(int *handles);

// For fork.c: the child begins with the same handles, and the kernel keeps those of the
// parent in saved[HANDLES]
void    file_fork(uint8_t *saved);
void    file_end_fork(const uint8_t *saved);

// The medium is gone: its files only return errors now
struct volume;
void    file_forget(const struct volume *v);

// close all files a program has left open
void    file_close_all(unsigned level);
