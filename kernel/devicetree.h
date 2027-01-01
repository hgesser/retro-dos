// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// devicetree.h: the firmware of the Pi describes the hardware for Linux. We know it
// ourselves, but some facts are only there

#pragma once
#include <stdint.h>

// The address of the WLAN chip. 0 = OK, -1 = not there. Only while booting, later a
// program may be where the description was
int device_tree_wlan(uint8_t mac[6]);
