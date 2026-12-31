// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemunet.h: the network adapter of "make run". QEMU does not emulate the one of the
// Pi 4, but it can connect one to the USB controller of the processor

#pragma once
#include <stdint.h>
#include "devices.h"

// Take over the device with this address, see qemuusb.c. serial_number = number of the
// text with it
void qemunet_open(int address, int serial_number);
int  qemunet_found(void);
int  qemunet_send(const void *data, uint32_t size);     // see bios.h
int  qemunet_receive(void *data, uint32_t room);
void qemunet_info(struct net_info *info);
