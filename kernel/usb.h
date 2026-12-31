// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// usb.h: find USB devices, read and write sticks

#pragma once
#include <stdint.h>
#include "bios.h"
#include "xhci.h"

// Find all devices, also behind hubs. The controller is already running
void usb_scan(void);
// Check whether something was plugged in or removed
void usb_poll(void);
// Information about device number n in the list, from 0. -1 = end
int  usb_device_info(uint32_t n, struct usb_info *info);

// Requests to the device without data
int  usb_clear_halt(struct usb_device *d, struct endpoint *e);

// Number of a device in messages, from 1
uint32_t usb_number(const struct usb_device *d);

// ---- usbmouse.c ----

// Take over a mouse, its endpoint d->mouse is set up. length = size of the
// description of its reports, it goes to buf, where there is room for this much
void mouse_add(struct usb_device *d, uint32_t interface, uint32_t max_packet,
               uint8_t *buf, uint32_t length);
void mouse_remove(struct usb_device *d);
// Something has happened, wherever the mouse is connected. y grows downwards, wheel
// is positive when turning it away from the user
void mouse_moved(int x, int y, int wheel, uint32_t buttons);
void mouse_present(int on);     // one more mouse or one less
int  mouse_read(struct mouse_event *event);     // function 11Fh

// ---- usbdisk.c ----

// Take over a device with mass storage, also several cards in one reader. Its
// endpoints are set up
void usbdisk_add(struct usb_device *d, uint32_t interface);
void usbdisk_remove(struct usb_device *d);
void usbdisk_poll(void);        // were cards in readers changed?
// Number of the medium, every new one gets a different one. 0 = none there
uint32_t usbdisk_medium(int disk);
// Number of the device and, in a card reader, the slot from 1, otherwise 0
int  usbdisk_where(int disk, uint32_t *device);
// transfer blocks of 512 bytes, 0 = OK
int  usbdisk_read(int disk, uint32_t block, uint32_t count, void *buf);
int  usbdisk_write(int disk, uint32_t block, uint32_t count, const void *buf);
