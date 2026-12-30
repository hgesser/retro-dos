// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// genet.h: network controller of type Broadcom GENET version 5, in the Raspberry
// Pi 4 and 400

#pragma once
#include <stdint.h>
#include "devices.h"

// base = address of the registers. 1 = there is such a controller. Afterwards it
// no longer sends or receives, whatever the firmware has done with it
int genet_open(uintptr_t base);
void genet_report(void);            // for debugging: show some registers
// Our address on the network, only after genet_start()
void genet_set_mac(const uint8_t *mac);
// Reset the controller, find the PHY and let it connect. address = where it
// should be. 0 = OK
int  genet_start(uint32_t address);
// Memory for packets, GENET_MEMORY bytes without cache. Without this, there is
// only the connection to the PHY
#define GENET_MEMORY 0x100000
void genet_use_memory(uint64_t memory);
// Has the cable been plugged in or out? Call it about once per second
void genet_poll(void);
int  genet_send(const void *data, uint32_t size);   // see bios.h
int  genet_receive(void *data, uint32_t room);
void genet_info(struct net_info *info);
