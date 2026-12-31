// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/utsname.h: name of the system, NetSurf tells it to web servers

#pragma once

struct utsname {
    char sysname[16], nodename[16], release[16], version[16], machine[16];
};

int uname(struct utsname *u);
