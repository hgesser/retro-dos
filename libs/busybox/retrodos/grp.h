/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   and the group */
#pragma once
#include "unix.h"
struct group {
    char *gr_name, *gr_passwd;
    gid_t gr_gid;
    char **gr_mem;
};
struct group *getgrgid(gid_t);
struct group *getgrnam(const char *name);
