// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ip.h: IP addresses as text, for the network programs

#pragma once
#include <stdint.h>
#include <stdio.h>

// "192.168.1.1", 0 = not an address
static inline int parse_ip(const char *s, uint8_t *ip)
{
    unsigned part[4];
    char rest;
    if (sscanf(s, "%3u.%3u.%3u.%3u%c", &part[0], &part[1], &part[2], &part[3],
               &rest) != 4) return 0;
    for (int i = 0; i < 4; i++) {
        if (part[i] > 255) return 0;
        ip[i] = part[i];
    }
    return 1;
}
