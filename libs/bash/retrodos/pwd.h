/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   pwd.h: the only user */
#pragma once
struct passwd {
    char *pw_name, *pw_passwd, *pw_dir, *pw_shell, *pw_gecos;
    uid_t pw_uid;
    gid_t pw_gid;
};
struct passwd *getpwuid(uid_t uid);
struct passwd *getpwnam(const char *name);
static inline void endpwent(void) {}
