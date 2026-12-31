// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usbmouse.h: reports of a USB mouse. The functions for the kernel are in usb.h

#pragma once
#include <stdint.h>
#include "devices.h"

// Place of a number in the report, both in bits. bits = 0: there is none
struct mouse_field {
    uint32_t at, bits;
};
struct mouse_layout {
    uint32_t has_id, id;        // the first byte tells the kind of the report
    struct mouse_field buttons[3], x, y, wheel;
};

// What is where in the reports? 1 = found, 0 = there is no mouse in the description
int mouse_parse(const uint8_t *description, uint32_t length,
                struct mouse_layout *layout);
// 1 = this was a report of the mouse
int mouse_decode(const struct mouse_layout *layout, const uint8_t *data, uint32_t n,
                 struct mouse_event *event);
