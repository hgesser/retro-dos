// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// arpa/inet.h: IPv4 addresses as text

#pragma once
#include <stdint.h>

#define AF_INET 2

struct in_addr { uint32_t s_addr; };

int inet_pton(int family, const char *s, void *address);
