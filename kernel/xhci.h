// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// xhci.h: USB controller following the xHCI standard

#pragma once
#include <stdint.h>
#include "devices.h"

// Speeds, numbers as in the standard
#define USB_FULL  1             // 12 Mbit/s
#define USB_LOW   2             // 1.5 Mbit/s
#define USB_HIGH  3             // 480 Mbit/s
#define USB_SUPER 4             // from 5 Gbit/s

// A request to the controller: 16 bytes. Requests are in a ring, at the end a
// link leads back to the start
struct trb {
    uint32_t low, high;         // usually an address
    uint32_t status;
    uint32_t control;           // type of the request, bit 0 = valid
};

struct ring {
    struct trb *trbs;
    uint64_t bus;               // their address as the controller sees it
    uint32_t next;              // the next request goes here
    uint32_t cycle;             // value of bit 0 in this round
};

// An endpoint is a channel to the device
struct endpoint {
    struct ring ring;
    uint32_t index;             // number in the controller, 0 = unused
    uint32_t address;           // number in the device, bit 7 = to us
    uint64_t last;              // address of the last request, on the bus
    int      done;              // done, then code and left are valid
    uint32_t code;
    uint32_t left;              // this many bytes were missing
    // Only for xhci_listen: called for every packet that arrives
    void   (*report)(struct endpoint *e, const uint8_t *data, uint32_t n);
    int      failed;            // error, the endpoint has stopped
};

struct usb_device {
    uint32_t controller;        // connected to this one, from 0
    uint32_t slot;              // number in the controller, 0 = free
    uint32_t speed;
    uint32_t root_port;         // port from 1, see xhci_ports
    uint32_t route;             // route through hubs, 4 bits per hub
    uint32_t depth;             // number of hubs in between
    // For slow devices the nearest fast hub translates
    uint32_t tt_slot, tt_port;
    uint32_t id;                // vendor and device
    uint32_t class;             // 3 = input, 8 = mass storage, 9 = hub
    char     vendor[DEVICE_NAME], product[DEVICE_NAME];
    struct usb_device *hub;     // connected to this hub, 0 = to the controller
    uint32_t port;              // and to this port of it
    uint32_t ports;             // only for hubs: number of ports
    struct endpoint control, in, out;
    struct endpoint mouse;      // a receiver can be keyboard and mouse at once
};

#define USB_ERROR -1
#define USB_STALL -2            // device refuses

// Start a controller, base = address of its registers, 0 = OK. It sees our
// memory at our addresses + offset. After success its ports follow those of the
// controllers before it
int  xhci_init(uintptr_t base, uint64_t offset);
// Can the last one that was started use our memory? If not, it is removed again
// and this returns -1
int  xhci_test(void);
int  xhci_stop(uintptr_t base); // 0 = it no longer accesses the memory
uint32_t xhci_status(uintptr_t base);       // for debugging
uint32_t xhci_port_state(int port);         // for debugging
int  xhci_ports(void);          // of all controllers together
int  xhci_connected(int port);  // is anything in the port (from 1)?
// Has anything been plugged in or removed there since the last call?
int  xhci_port_changed(int port);
// Reset a port, returns the speed, 0 = error
uint32_t xhci_reset_port(int port);

// Register a device, speed, root_port and so on are already filled in
int  xhci_add_device(struct usb_device *d);
void xhci_remove_device(struct usb_device *d);
int  xhci_set_control_size(struct usb_device *d, uint32_t max_packet);
int  xhci_set_hub(struct usb_device *d, uint32_t ports, uint32_t think_time);
// Set up a bulk endpoint, e is d->in or d->out
int  xhci_add_bulk(struct usb_device *d, struct endpoint *e,
                   uint32_t address, uint32_t max_packet, uint32_t burst);

// Set up an interrupt endpoint, e is d->in or d->mouse, interval as in the descriptor
int  xhci_add_interrupt(struct usb_device *d, struct endpoint *e, uint32_t address,
                        uint32_t max_packet, uint32_t interval);

// Wait for packets without stopping: count buffers, size bytes apart, are ready
// and are reused after every packet. Call it again after an error
void xhci_listen(struct usb_device *d, struct endpoint *e, void *buffers,
                 uint32_t count, uint32_t size, uint32_t max_packet);
void xhci_poll(void);           // distribute what has arrived

// Transfer: returns the number of bytes, USB_ERROR or USB_STALL. data must not
// cross a 64 KB boundary
int  xhci_control(struct usb_device *d, uint32_t type, uint32_t request,
                  uint32_t value, uint32_t index, void *data, uint32_t n);
int  xhci_bulk(struct usb_device *d, struct endpoint *e, void *data,
               uint32_t n, uint32_t timeout_ms);
