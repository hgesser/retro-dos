// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wlan.h: WLAN chip of type Broadcom/Cypress 43455 or Synaptics 43456. It is a
// computer of its own without a program, the kernel has to load that. It also does
// most of the work for WPA2

#pragma once
#include <stdint.h>
#include "devices.h"

// Where the chip is on this Pi
struct wlan_slot {
    uintptr_t base;             // address of the registers of its controller
    uint32_t  clock;            // clock of the controller in Hz
    void    (*power)(int on);   // turn the chip on or off
};

// Turn the chip on and ask who it is. Everything it finds out is a message, see
// dmesg. 1 = the chip is there
int wlan_open(const struct wlan_slot *slot);
// Load the program from drive A: and start it. Only after drives_update()
void wlan_start(void);
// Function 12Dh, see devices.h
int64_t wlan_scan(struct wlan_network *networks, uint64_t max);

// For net.c. Connect, notice when the connection is lost, and fetch packets. Call it
// often, it waits at most some milliseconds
void wlan_poll(void);
int  wlan_up(void);                                 // 1 = connected
int  wlan_send(const void *data, uint32_t size);    // 0 = OK, as in bios.h
int  wlan_receive(void *data, uint32_t room);       // size, 0 = none
int  wlan_info(struct net_info *info);              // 0 = OK, -1 = no WLAN
int  wlan_state(struct wlan_state *state);          // function 12Eh
int  wlan_reconfigure(void);                        // function 12Fh
