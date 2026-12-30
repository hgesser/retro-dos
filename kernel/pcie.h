// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pcie.h: PCI Express in the Raspberry Pi 4. There is only one device on the
// bus, the USB controller VL805

#pragma once
#include <stdint.h>
#include "devices.h"

#define PCIE_OK      0
#define PCIE_MISSING 1          // does not exist here (QEMU)
#define PCIE_NO_LINK 2          // the device does not answer

// This is where the processor sees the registers of the device
#define PCIE_WINDOW  0x600000000UL

int pcie_present(void);         // 0 = QEMU, which lacks the bus
// Turn on the bus and establish the link
int pcie_init(void);
// Turn on the device, its registers then appear at PCIE_WINDOW
void pcie_enable_device(void);

#define PCIE_BUSES   2          // bus 0 = the bridge, bus 1 = the device

// Read the configuration, reg is divisible by 4. All ones = nothing there
uint32_t pcie_read_config(uint32_t bus, uint32_t device, uint32_t function,
                          uint32_t reg);

uint32_t pcie_status(void);     // for debugging

// ---- pci.c ----

// Reads the configuration, see pcie_read_config. Every model has its own function
typedef uint32_t pci_reader(uint32_t bus, uint32_t device, uint32_t function,
                            uint32_t reg);

void pci_list(pci_reader *read);    // show all devices
// Information about device number n in the list, from 0. -1 = end
int  pci_device(pci_reader *read, uint32_t n, struct pci_info *info);
