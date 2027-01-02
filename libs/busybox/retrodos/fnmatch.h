/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   Does a name match a pattern? */
#pragma once
#define FNM_NOMATCH  1
#define FNM_NOESCAPE 1
#define FNM_PATHNAME 2
#define FNM_PERIOD   4
#define FNM_CASEFOLD 16
int fnmatch(const char *pattern, const char *name, int flags);
