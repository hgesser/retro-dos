// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// rp1.h: the RP1 in the Raspberry Pi 5 and 500. This chip contains the devices
// at the 40-pin header, USB and the network. It is connected by PCI Express

#pragma once
#include <stdint.h>

// The firmware has already set up PCI Express, and with pciex4_reset=0 in
// config.txt it leaves it that way. The processor sees the RP1 at one of these
// addresses. The first one is what the firmware of a Pi 500 reports, the second
// one is used by Linux
#define RP1_FIRMWARE 0x1C00000000UL
#define RP1_LINUX    0x1F00000000UL

// Work out the address from the registers of the PCIe controller. 0 = not found,
// *reason says why
uintptr_t rp1_find(const char **reason);
// Let the RP1 read and write our memory, and give power to the USB ports. The USB
// controllers must be stopped. rp1 = address from rp1_find
void rp1_open_memory(uintptr_t rp1);
// It then sees our memory at our addresses + RP1_MEMORY, as with Linux
#define RP1_MEMORY   0x1000000000UL
// Read the configuration of the bridge (bus 0) and the RP1 (bus 1), see pcie.h
uint32_t rp1_read_config(uint32_t bus, uint32_t device, uint32_t function,
                         uint32_t reg);
void rp1_report(void);          // for debugging: show these registers

// Devices in the RP1, relative to the address from rp1_find
#define RP1_UART0 0x030000
#define RP1_GPIO  0x0D0000      // function of the pins
#define RP1_PADS  0x0F0000      // their electrical properties
#define RP1_CLOCKS 0x018000
#define RP1_GPIO_OUT 0x0E0000   // level of the pins if we decide about it
#define RP1_ETH   0x100000      // network controller, Cadence GEM
#define RP1_USB0  0x200000      // two USB controllers of type xHCI
#define RP1_USB1  0x300000
#define RP1_SIZE  0x410000
