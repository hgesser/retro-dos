// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// decode.h: what is in a packet?

#pragma once
#include <stdint.h>

#define ANY -1

struct packet {
    // Filled in by the caller
    const uint8_t *data;        // begins with the header of Ethernet
    unsigned size;              // bytes at data
    unsigned length;            // on the cable, at least size

    // Found out by decode()
    int      type;              // 0x0800 = IPv4, 0x0806 = ARP, 0x86DD = IPv6
    int      protocol;          // of IP: 1 = ICMP, 6 = TCP, 17 = UDP, 58 = ICMPv6
    unsigned address;           // size of an IP address, 0 = there is none
    uint8_t  from[16], to[16];
    int      from_port, to_port;    // ANY = none
    char     text[400];         // one line for the user, only printable ASCII
};

// The packet comes from the network, so nothing in it can be relied on
void decode(struct packet *p);
