/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   unix.h: what Bash expects from Unix and our C library does not have. Every file of Bash
   sees it first. The functions are in unix.c */
#pragma once
#include <dir.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <signal.h>
#include <stddef.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <termios.h>
#include <wchar.h>
#include <wctype.h>

/* Otherwise Bash expects things from before POSIX */
#define _POSIX_VERSION 200112L

typedef int uid_t;
typedef int gid_t;

/* Bash wants to know whether two names are the same file */
struct bash_stat {
    unsigned st_mode, st_dev, st_nlink, st_rdev;
    uid_t    st_uid;
    gid_t    st_gid;
    unsigned long st_ino;
    long     st_size, st_blocks;
    time_t   st_mtime, st_atime, st_ctime;
};
int bash_stat(const char *path, struct bash_stat *s);
int bash_fstat(int handle, struct bash_stat *s);
void bash_poll_break(void);                      // for QUIT: Ctrl-C without a call of the BDOS
#define stat    bash_stat
#define lstat   bash_stat
#define fstat   bash_fstat
#define S_IFBLK 0060000                          /* there are none of these */
#define S_ISBLK(mode) 0
#define S_ISLNK(mode) 0
#define S_ISUID 04000
#define S_ISGID 02000
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IXUSR 0100
#define S_IRWXG 0070
#define S_IRGRP 0040
#define S_IWGRP 0020
#define S_IXGRP 0010
#define S_IRWXO 0007
#define S_IROTH 0004
#define S_IWOTH 0002
#define S_IXOTH 0001

/* Names with slashes, and a:/dos instead of A:\dos. chdir() also changes the drive */
char *bash_getcwd(char *buf, size_t size);
int   bash_chdir(const char *path);
int   bash_open(const char *path, int flags, ...);
int   eaccess(const char *path, int mode);
int   bash_execve(const char *path, char *const argv[], char *const env[]);
#define getcwd  bash_getcwd
#define chdir   bash_chdir
#define open    bash_open
#define execve  bash_execve
size_t bash_strip_cr(char *s, size_t n);
char *bash_absolute(const char *path);          /* new memory */
int   bash_is_drive(const char *path, int i);   /* is the colon at i the one of a drive? */
char *bash_program(char *path);                 /* append .com, .exe or .bat if it exists */
void  bash_cut_extension(char *name);           /* and the other way round */

/* There is only one user */
static inline uid_t getuid(void)  { return 1000; }
static inline uid_t geteuid(void) { return 1000; }
static inline gid_t getgid(void)  { return 1000; }
static inline gid_t getegid(void) { return 1000; }
static inline int   setuid(uid_t) { return 0; }
static inline int   setgid(gid_t) { return 0; }
static inline mode_t umask(mode_t)   { return 022; }
static inline pid_t getpgrp(void)    { return 1; }
static inline int   fchmod(int, mode_t) { return 0; }
static inline unsigned alarm(unsigned) { return 0; }
#define TIOCSWINSZ 0x5414                        /* fails: the screen keeps its size */
#define TCOOFF 0                                 /* Ctrl-S and Ctrl-Q do nothing */
#define TCOON  1
static inline int   tcflow(int, int) { return 0; }
static inline char *ttyname(int)     { return "/dev/tty"; }
char *mktemp(char *name);
int gethostname(char *name, size_t size);
#define P_tmpdir "a:/"

/* locale.c has these also without characters of more than one byte */
extern int locale_utf8locale, locale_mb_cur_max;
