// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fnmatch.h: compare a name with a pattern as the shell of Unix does, see scp.c

#pragma once
int fnmatch(const char *pattern, const char *name, int flags);      // 0 = fits
