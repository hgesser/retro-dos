// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbkbd.h: USB keyboard. It provides the same characters as a terminal on the
// serial port, so special keys are ESC sequences

#pragma once
#include <stdint.h>
#include "devices.h"
#include "xhci.h"

// Take over a keyboard, its endpoint d->in is set up
void keyboard_add(struct usb_device *d, uint32_t interface,
                  uint32_t max_packet);
void keyboard_remove(struct usb_device *d);     // removed

// A keyboard that is not at an xHCI controller: it is there, and it has sent a report of
// 8 bytes
void keyboard_present(void);
void keyboard_report(const uint8_t *data);

// Functions 121h and 122h, see devices.h
int  keyboard_info(uint32_t n, struct keyboard_info *info);
int  keyboard_layout(const char *name, uint32_t which);

int  keyboard_ready(void);      // is a character waiting?
char keyboard_read(void);       // only call if one is waiting
