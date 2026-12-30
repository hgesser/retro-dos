// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// devices.h: information about devices and drives, for lspci, lsusb and df

#pragma once
#include <stdint.h>

#define DEVICE_NAME 96          // room for a name including the final 0

// Function 104h, texts are empty if they are not in pci.ids
struct pci_info {
    uint32_t bus, device, function;
    uint32_t vendor_id, device_id;
    uint32_t class;             // class and subclass, 8 bits each
    uint32_t revision;
    char     class_name[DEVICE_NAME];
    char     vendor[DEVICE_NAME];
    char     name[DEVICE_NAME];
};

// Function 105h, texts from usb.ids or from the device itself
struct usb_info {
    uint32_t bus;               // 1 = USB 2 and older, 2 = USB 3
    uint32_t number;            // number of the device, from 1
    uint32_t vendor_id, product_id;
    uint32_t class;             // 3 = input, 8 = mass storage, 9 = hub
    uint32_t speed;             // in kbit/s
    uint32_t hub;               // number of the hub in front, 0 = none
    uint32_t port;              // connected to this port of it, from 1
    uint32_t ports;             // for a hub: number of its ports
    char     vendor[DEVICE_NAME];
    char     product[DEVICE_NAME];
};

// Function 106h: where is a drive?
#define PLACE_RAMDISK 0
#define PLACE_SD      1
#define PLACE_USB     2
struct drive_place {
    uint32_t type;              // PLACE_...
    uint32_t device;            // USB only: number of the device
    uint32_t slot;              // slot of a card reader, 0 = none
    uint32_t partition;         // 0 = medium without partitions
};
