// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// gem.h: network controller of type Cadence GEM, in the RP1 of the Raspberry
// Pi 5 and 500

#pragma once
#include <stdint.h>
#include "devices.h"

// base = address of the registers. 1 = there is such a controller. Afterwards it
// no longer sends or receives, whatever the firmware has done with it
int gem_open(uintptr_t base);
void gem_report(void);              // for debugging: show some registers
// Our address on the network. The controller may still know it from the firmware,
// 0 = it does not
int  gem_get_mac(uint8_t *mac);
void gem_set_mac(const uint8_t *mac);
// Find the PHY and let it connect. address = where it should be. 0 = OK
int  gem_start(uint32_t address);
// Memory for packets, GEM_MEMORY bytes without cache. The controller sees it at
// memory + offset. Without this, there is only the connection to the PHY
#define GEM_MEMORY 0x200000
void gem_use_memory(uint64_t memory, uint64_t offset);
// Has the cable been plugged in or out? Call it about once per second
void gem_poll(void);
int  gem_send(const void *data, uint32_t size);     // see bios.h
int  gem_receive(void *data, uint32_t room);
void gem_info(struct net_info *info);
