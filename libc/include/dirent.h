// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// dirent.h: read directories as in Unix, see also dir.h
#pragma once

struct dirent {
    char d_name[256];
};

typedef struct __dir DIR;

DIR           *opendir(const char *path);   // NULL = error
struct dirent *readdir(DIR *d);             // NULL = end
int            closedir(DIR *d);
