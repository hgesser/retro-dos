// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// scp.h: what only scp needs, see scp.c. It sees names in UTF-8 and with /, the way they
// go over the network: /d:/dir/file is d:\dir\file

#pragma once
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>

// ---- Files ----

int scp_path(char *dos, size_t size, const char *path);             // 0 = too long
int scp_open(const char *path, int flags);
int scp_stat(const char *path, struct stat *s);
int scp_fstat(int fd, struct stat *s);
int scp_access(const char *path, int mode);
int scp_mkdir(const char *path);
DIR *scp_opendir(const char *path);
struct dirent *scp_readdir(DIR *d);
int utimes(const char *path, const struct timeval times[2]);        // access, change

#define open(path, flags, ...) scp_open(path, flags)
#undef  stat
#define stat(path, s)          scp_stat(path, s)
#define fstat(fd, s)           scp_fstat(fd, s)
#define access(path, mode)     scp_access(path, mode)
#undef  mkdir
#define mkdir(path, mode)      scp_mkdir(path)
#define opendir(path)          scp_opendir(path)
#define readdir(d)             scp_readdir(d)
#define st_atime st_mtime
#define d_ino    d_name[0]              // it only wants to know whether it is 0

// Our files do not have such permissions, and never are too long: they are created anew
static inline int chmod(const char *path, mode_t mode) { (void)path, (void)mode; return 0; }
static inline mode_t umask(mode_t mode) { (void)mode; return 022; }
static inline int ftruncate(int fd, off_t size) { (void)fd, (void)size; return 0; }

// ---- Messages to the other side ----

FILE *scp_fdopen(int fd, const char *mode);
int   scp_fprintf(FILE *f, const char *format, ...);
#define fdopen(fd, mode) scp_fdopen(fd, mode)
#define fprintf          scp_fprintf

// ---- Options ----

extern char *optarg;
extern int   optind;
int getopt(int argc, char *const *argv, const char *options);
