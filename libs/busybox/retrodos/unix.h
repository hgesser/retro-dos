/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   unix.h: what BusyBox expects from Unix and our C library does not have. Every file of
   BusyBox sees it first. The functions are in unix.c */
#pragma once
#include <dir.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* dir.h has these for fnsplit(), and awk something else */
#undef WILDCARDS
#undef EXTENSION
#undef FILENAME
#undef DIRECTORY
#undef DRIVE

#define PATH_MAX 260
#define NAME_MAX 255

typedef int uid_t;
typedef int gid_t;
typedef int socklen_t;
typedef unsigned long ino_t;
typedef unsigned dev_t, nlink_t;
typedef long blkcnt_t, blksize_t;

/* ---- Files. The names can have slashes, and /dev/null and /dev/tty exist ---- */

struct rd_stat {
    unsigned st_mode, st_dev, st_nlink, st_rdev;
    uid_t    st_uid;
    gid_t    st_gid;
    ino_t    st_ino;                            /* from the full name, see unix.c */
    long     st_size, st_blocks, st_blksize;
    struct timespec st_mtim, st_atim, st_ctim;  /* there is only one time */
};
#define st_mtime st_mtim.tv_sec
#define st_atime st_atim.tv_sec
#define st_ctime st_ctim.tv_sec
int   rd_stat(const char *path, struct rd_stat *s);
int   rd_fstat(int handle, struct rd_stat *s);
int   rd_open(const char *path, int flags, ...);
int   rd_access(const char *path, int mode);
FILE *rd_fopen(const char *path, const char *mode);
FILE *rd_fdopen(int handle, const char *mode);
ssize_t rd_read(int handle, void *data, size_t n);
ssize_t rd_write(int handle, const void *data, size_t n);
int   rd_close(int handle);
int   rd_dup2(int from, int to);
int   rd_has_cr(int handle);
int   rd_rename(const char *from, const char *to);
int   rd_unlink(const char *path);
int   rd_rmdir(const char *path);
int   rd_mkdir(const char *path, mode_t mode);
char *rd_getcwd(char *buf, size_t size);
char *rd_realpath(const char *path, char *full);
int   rd_chdir(const char *path);
#define stat     rd_stat
#define lstat    rd_stat
#define fstat    rd_fstat
#define open     rd_open
#define access   rd_access
#define fopen    rd_fopen
#define fdopen   rd_fdopen
#define read     rd_read
#define write    rd_write
#define close    rd_close
#define dup2     rd_dup2
#define rename   rd_rename
#define unlink   rd_unlink
#define rmdir    rd_rmdir
#define mkdir    rd_mkdir
#define getcwd   rd_getcwd
#define realpath rd_realpath
#define chdir    rd_chdir
#define fseeko   fseek
#define ftello   ftell

#define O_NOFOLLOW  0
#define O_DIRECTORY 0
#define O_SYNC      0
#define S_IFBLK  0060000                        /* there are none of these */
#define S_IFLNK  0120000
#define S_IFSOCK 0140000
#define S_ISBLK(mode)  0
#define S_ISLNK(mode)  0
#define S_ISSOCK(mode) 0
#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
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

#define UTIME_NOW  0x3FFFFFFF
#define UTIME_OMIT 0x3FFFFFFE
#define AT_FDCWD   -100
#define AT_SYMLINK_NOFOLLOW 0x100
int utimes(const char *path, const struct timeval times[2]);
int utimensat(int dir, const char *path, const struct timespec times[2], int flags);
int futimens(int handle, const struct timespec times[2]);
int chmod(const char *path, mode_t mode);       /* without w the file is read-only */
int fchmod(int handle, mode_t mode);
int ftruncate(int handle, off_t size);
int link(const char *from, const char *to);     /* no links, see program.h for programs */
int symlink(const char *from, const char *to);
ssize_t readlink(const char *path, char *buf, size_t size);
int mknod(const char *path, mode_t mode, dev_t device);
int mkfifo(const char *path, mode_t mode);

/* ---- The user. There is only one ---- */

static inline uid_t getuid(void)  { return 1000; }
static inline uid_t geteuid(void) { return 1000; }
static inline gid_t getgid(void)  { return 1000; }
static inline gid_t getegid(void) { return 1000; }
static inline int setuid(uid_t) { return 0; }
static inline int setgid(gid_t) { return 0; }
static inline int seteuid(uid_t) { return 0; }
static inline int setegid(gid_t) { return 0; }
static inline int chown(const char *, uid_t, gid_t)  { return 0; }
static inline int lchown(const char *, uid_t, gid_t) { return 0; }
static inline int fchown(int, uid_t, gid_t) { return 0; }
static inline mode_t umask(mode_t) { return 022; }
int getgroups(int size, gid_t *list);
int getgrouplist(const char *user, gid_t group, gid_t *list, int *count);

/* ---- Programs ---- */

#define vfork fork
static inline pid_t setsid(void) { return 1; }
static inline int   setpgrp(void) { return 0; }
static inline pid_t getpgrp(void) { return 1; }
extern char **environ;                          /* a copy, changed by these */
char *rd_getenv(const char *name);
int   rd_setenv(const char *name, const char *value, int overwrite);
int   rd_unsetenv(const char *name);
int   rd_putenv(char *text);
int   rd_execvp(const char *name, char *const argv[]);
#define getenv   rd_getenv
#define setenv   rd_setenv
#define unsetenv rd_unsetenv
#define putenv   rd_putenv
#define execvp   rd_execvp
char *rd_program(char *path);                   /* append .com, .exe or .bat if it exists */

/* ---- And the rest ---- */

/* BusyBox has functions of its own with these names */
#define itoa     busybox_itoa
#define read_key busybox_read_key

#define SSIZE_MAX LONG_MAX
#define SIGVTALRM 26
#define SIGXCPU   24
#define SIGXFSZ   25
static inline int getpagesize(void) { return 4096; }
#undef  RAND_MAX
#define RAND_MAX 0x7FFFFFFF
#define rand     rd_rand
int rand(void);
int mkstemp(char *name);
char *mktemp(char *name);
int sigsuspend(const sigset_t *set);
FILE *freopen(const char *path, const char *mode, FILE *f);
#define alloca __builtin_alloca
int fchdir(int handle);
int chroot(const char *path);
int settimeofday(const struct timeval *t, const void *zone);
char *strptime(const char *s, const char *format, struct tm *t);
int scandir(const char *path, struct dirent ***list, int (*wanted)(const struct dirent *),
            int (*compare)(const struct dirent **, const struct dirent **));
int alphasort(const struct dirent **a, const struct dirent **b);

#define CLOCK_REALTIME  0
#define CLOCK_MONOTONIC 1
typedef int clockid_t;
int clock_gettime(clockid_t clock, struct timespec *t);
int clock_settime(clockid_t clock, const struct timespec *t);
size_t rd_strftime(char *buf, size_t size, const char *format, const struct tm *t);
#define strftime rd_strftime
long sysconf(int what);
#define _SC_ARG_MAX 1
#define _SC_CLK_TCK 2
static inline unsigned alarm(unsigned) { return 0; }
static inline void sync(void) { }
int   rd_system(const char *command);           /* with Bash, otherwise with COMMAND.COM */
FILE *rd_popen(const char *command, const char *mode);
int   rd_pclose(FILE *f);
#define system rd_system
#define popen  rd_popen
#define pclose rd_pclose
char *rd_which(const char *name);
struct option;
int   rd_getopt_long(int argc, char *const *argv, const char *options, const struct option *longer,
                     int *index);
char *rd_find_program(const char *name, char **list);
