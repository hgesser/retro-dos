// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// os_retrodos.h: how files, directories and characters work here, for Vim. config.h reads
// it before all headers of Vim. The functions are in os_retrodos.c

#pragma once
#include <ctype.h>
#include <dir.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <limits.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

// Vim has the same names for something else
#undef MOUSE_LEFT
#undef MOUSE_MIDDLE
#undef MOUSE_RIGHT

// Files have no owner. readdirex() gets "" for both names
typedef int uid_t, gid_t;
struct passwd { char *pw_name; };
struct group  { char *gr_name; };
#define getpwuid(id) ((struct passwd *)0)
#define getgrgid(id) ((struct group *)0)
#define st_uid st_mode
#define st_gid st_mode

// ---- Names of files ----

// Where Vim looks for its files. A: forgets everything, so _vimrc may be in the main
// directory of any drive from C: on, see mch_getenv()
#define DFLT_BDIR  ".,$TEMP,a:\\"
#define DFLT_DIR   ".,$TEMP,a:\\"
#define TEMPDIRNAMES "$TEMP", "$TMP", "a:\\", "."
#define TEMPNAMELEN 256

// For the rest DOS rules: names from $VIM and $HOME, \ between directories, lines that end
// with CR LF
#include "os_dos.h"

#define BINARY_FILE_IO
#define USE_FNAME_CASE              // show names as they are on the disk
#define BASENAMELEN   250
#define MAXPATHL      260
#define CMDBUFFSIZE   1024
#define USE_GETCWD
#define DFLT_MAXMEM    (64 * 1024)          // in KB, per text and for all of them
#define DFLT_MAXMEMTOT (256 * 1024)

// ---- System calls ----

typedef void (*sighandler_T)(int);
#define SIGPROTOARG   (int)
#define SIGDEFARG(s)  (int s __attribute__((unused)))
#define SIGDUMMYARG   0

#define JMP_BUF       jmp_buf
#define SETJMP(x)     setjmp(x)
#define LONGJMP       longjmp

#define vim_mkdir(x, y)      mkdir((char *)(x), y)
#define mch_rmdir(x)         rmdir((char *)(x))
#define mch_remove(x)        vim_retro_remove((char *)(x))
#define mch_rename(from, to) rename(from, to)
#define mch_chdir(x)         vim_retro_chdir(x)
#define _commit(handle)      fsync(handle)
#define mch_setenv(n, v, x)  setenv(n, vim_retro_name(v), x)
#define mch_memmove(to, from, n) memmove((char *)(to), (char *)(from), n)

#define dup(handle)  vim_retro_dup(handle)

int vim_retro_dup(int handle);      // only as Vim uses it: handle 0 is the keyboard again
int vim_retro_remove(const char *name);
int vim_retro_chdir(const char *path);

// ---- Characters ----

// Inside of Vim all text is UTF-8, so nothing in a file gets lost. The screen, the keyboard
// and the system have CP437. Names of files change on their way to the C library
char   *vim_retro_name(const void *name);
struct dirent *vim_retro_readdir(DIR *dir);
char   *vim_retro_getcwd(char *buf, size_t size);
unsigned char *vim_retro_from_dos(unsigned char *text, int *length);
int     vim_retro_is_ascii(long from, long to);

#define open(name, ...)     open(vim_retro_name(name), __VA_ARGS__)
#define fopen(name, mode)   fopen(vim_retro_name(name), mode)
#define stat(name, buf)     stat(vim_retro_name(name), buf)
#define access(name, mode)  access(vim_retro_name(name), mode)
#define mkdir(name, mode)   mkdir(vim_retro_name(name), mode)
#define rmdir(name)         rmdir(vim_retro_name(name))
#define rename(from, to)    rename(vim_retro_name(from), vim_retro_name(to))
#define opendir(name)       opendir(vim_retro_name(name))
#define readdir(dir)        vim_retro_readdir(dir)
#define getcwd(buf, size)   vim_retro_getcwd(buf, size)

#define CODESET 0
char *nl_langinfo(int item);

// ---- Screen ----

// Vim has these two only for the systems it knows
struct cellsize { int cs_xpixel, cs_ypixel; };
extern int newline_on_exit;
#define e_screen_mode_setting_not_supported e_invalid_argument

int   tgetent(char *buf, const char *name);
#define TGETFLAG_TRUE 1
int   tgetnum(const char *name);
int   tgetflag(const char *name);
char *tgoto(const char *text, int column, int row);
int   tputs(const char *text, int lines, int (*out)(int));
