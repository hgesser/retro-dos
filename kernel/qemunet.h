// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemunet.h: the network adapter of "make run". QEMU does not emulate the one of the
// Pi 4, but it can connect one to the USB controller of the processor

#pragma once
#include <stdint.h>
#include "devices.h"

// base = address of the USB controller (Synopsys DesignWare 2). Only call this if
// there is no real network adapter, because it resets the controller. 1 = found
int  qemunet_open(uintptr_t base);
int  qemunet_send(const void *data, uint32_t size);     // see bios.h
int  qemunet_receive(void *data, uint32_t room);
void qemunet_info(struct net_info *info);
