/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   The name and the version of the system */
#pragma once
struct utsname {
    char sysname[16], nodename[16], release[16], version[32], machine[16];
};
int uname(struct utsname *u);
