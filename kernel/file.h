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

// Redirection: handles 0 to 2 of the running program point to the console or to
// an open file
int     file_redirect(int handle, int nr);      // returns the old assignment
int     file_is_console(int handle);
void    file_inherit(unsigned level);           // take over from the caller

// A pipe: what goes into handles[1] comes out of handles[0]. It is only in memory. Nobody
// else runs while the program reads, so an empty pipe is at its end
int     file_pipe(int *handles);

// For fork.c: the child begins with the same files. At its end the parent gets back its
// redirections and what the child has closed
void    file_fork(void);
void    file_end_fork(void);

// The medium is gone: its files only return errors now
struct volume;
void    file_forget(const struct volume *v);

// close all files a program has left open
void    file_close_all(unsigned owner);
