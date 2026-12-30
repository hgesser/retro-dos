// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// net.h: TCP/IP. Only net.c knows lwIP

#pragma once
#include <stdint.h>
#include "devices.h"

void net_init(void);                // after bios.find_devices()
// Fetch packets, answer them, and whatever else is due. There are no interrupts
// for this, so call it often. It does not wait
void net_poll(void);
// Add the addresses of adapter n. Its other fields come from the BIOS
void net_addresses(uint32_t n, struct net_info *info);
// These are the BDOS functions 10Bh to 10Dh, see devices.h. Two of them wait, and
// Ctrl-C can end the program meanwhile
int  net_arp_entry(uint32_t n, struct arp_entry *entry);
int  net_arp(struct arp_entry *entry);
int  net_ping(struct ping *ping);
