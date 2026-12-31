// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// errno.h: that of the C library and what is missing there

#pragma once
#include_next <errno.h>

#define E2BIG        7
#define ENOTDIR      20
#define ENAMETOOLONG 36
#define EILSEQ       84
#define EAFNOSUPPORT 97
