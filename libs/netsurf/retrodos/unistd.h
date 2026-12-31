// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// unistd.h: that of the C library and what is missing there

#pragma once
#include_next <unistd.h>

#define R_OK 4
#define W_OK 2

char *realpath(const char *path, char *result);
