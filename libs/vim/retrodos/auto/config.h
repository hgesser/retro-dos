// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// config.h: what Vim has to know about Retro-DOS. Elsewhere its configure writes this file.
// Neither UNIX nor MSWIN nor AMIGA is defined, so every system-specific part is left out,
// and os_retrodos.c takes its place

#pragma once

// ---- How much of Vim ----

// Everything, also scripts and colors for languages, except for what needs processes, a
// mouse or a window system
#define FEAT_NORMAL
#define FEAT_VIMINFO                // os_dos.h already needs it

// ":version" and the first screen have to say that this Vim is modified, see LICENSE
#define MODIFIED_BY "Retro-DOS, github.com/hgesser/retro-dos"

// ---- C compiler and library ----

#define VIM_SIZEOF_INT  4
#define VIM_SIZEOF_LONG 8
#define SIZEOF_OFF_T    8
#define SIZEOF_TIME_T   8
#define HAVE_ATTRIBUTE_UNUSED 1
#define HAVE_DATE_TIME 1

#define HAVE_DIRENT_H 1
#define HAVE_ERRNO_H 1
#define HAVE_FCNTL_H 1
#define HAVE_ICONV_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LOCALE_H 1
#define HAVE_MATH_H 1
#define HAVE_SETJMP_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define HAVE_WCTYPE_H 1

#define HAVE_GETCWD 1
#define HAVE_GETTIMEOFDAY 1
#define HAVE_ICONV 1               // the one of NetSurf
#define HAVE_LOCALTIME_R 1
#define HAVE_MEMSET 1
#define HAVE_NANOSLEEP 1
#define HAVE_OPENDIR 1
#define HAVE_QSORT 1
#define HAVE_RENAME 1
#define HAVE_SETENV 1
#define HAVE_STRCASECMP 1
#define HAVE_STRCOLL 1
#define HAVE_STRERROR 1
#define HAVE_STRFTIME 1
#define HAVE_STRICMP 1
#define HAVE_STRNCASECMP 1
#define HAVE_STRNICMP 1
#define HAVE_STRPBRK 1
#define HAVE_STRTOL 1
#define HAVE_TZSET 1
#define HAVE_UNSETENV 1
#define HAVE_USLEEP 1

// ---- Provided by os_retrodos.c ----

#define HAVE_TGETENT 1              // what the screen understands
#define HAVE_NL_LANGINFO_CODESET 1  // the character set inside of Vim is UTF-8
#define HAVE_TOTAL_MEM 1

#include "os_retrodos.h"
