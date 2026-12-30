// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ids.h: names for the numbers of PCI and USB devices, from the files
// a:\dos\pci.ids and a:\dos\usb.ids

#pragma once
#include <stdint.h>
#include "devices.h"

#define IDS_PCI 0
#define IDS_USB 1

#define IDS_NAME DEVICE_NAME    // room for a name including the final 0

// Names of vendor and device, empty = not in the file
void ids_device(int database, uint32_t vendor, uint32_t device,
                char *vendor_name, char *device_name);
// Name of a device class. If the file does not know the subclass, it is the
// name of the class
void ids_class(int database, uint32_t class, uint32_t subclass, char *name);
