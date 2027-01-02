/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   The only user */
#pragma once
#include "unix.h"
struct passwd {
    char *pw_name, *pw_passwd, *pw_gecos, *pw_dir, *pw_shell;
    uid_t pw_uid;
    gid_t pw_gid;
};
struct passwd *getpwuid(uid_t);
struct passwd *getpwnam(const char *name);
