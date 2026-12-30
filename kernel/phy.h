// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// phy.h: the chip between the network controller and the cable (PHY). Its first
// 16 registers are standardized, so this is the same on all models

#pragma once
#include <stdint.h>
#include "devices.h"

#define PHY_ADDRESSES 32

// Access to the registers of a PHY, provided by the network controller.
// read returns 0 to FFFFh, -1 = no answer from the controller
struct phy_bus {
    int  (*read)(uint32_t address, uint32_t reg);
    void (*write)(uint32_t address, uint32_t reg, uint16_t value);
};

// Find the PHY, try the address "first" before all others. Returns its address,
// -1 = there is none
int phy_find(const struct phy_bus *bus, uint32_t first);
uint32_t phy_id(const struct phy_bus *bus, uint32_t address);
// Agree with the other end of the cable on a speed. Takes a few seconds, this
// function does not wait for it
void phy_start(const struct phy_bus *bus, uint32_t address);
// The signals between controller and PHY must not all change at the same moment.
// Broadcom's chips can delay their clock for that: when receiving, sending or
// both. Does nothing with other chips. *before = the old settings, for debugging
void phy_delays(const struct phy_bus *bus, uint32_t address, int receiving,
                int sending, uint32_t *before);
// Fill in state, speed and full_duplex
void phy_state(const struct phy_bus *bus, uint32_t address,
               struct net_info *info);
