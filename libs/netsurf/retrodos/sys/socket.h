// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/socket.h: NetSurf does not open connections this way

#pragma once
#include <arpa/inet.h>

static inline int socket(int family, int type, int protocol)
{
    (void)family, (void)type, (void)protocol;
    return -1;
}
