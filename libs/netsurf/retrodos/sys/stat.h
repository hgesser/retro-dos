// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/stat.h: that of the C library, which does not know permissions

#pragma once
#include_next <sys/stat.h>
#include <dir.h>

#define S_IRWXU 0700
#define mkdir(path, ...) mkdir(path)
