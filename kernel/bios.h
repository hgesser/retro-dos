// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios.h

#pragma once
#include <stdint.h>
#include "devices.h"
#include "image.h"

// Device numbers for read_blocks
#define DEV_RAMDISK 0
#define DEV_SD      1
#define DEV_USB     2           // first USB medium, others follow
#define USB_DISKS   32          // at most this many

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
    int  (*conready)(void);     // 1 = conin has a character and will not wait
    void (*init)(void);         // serial port and screen
    void (*find_devices)(void); // SD card, PCI and USB, lists everything
    // Check whether media have come or gone
    void (*poll_devices)(void);
    // Number of the medium, every new one gets a different one. 0 = none there
    uint32_t (*medium)(int dev);
    // Information about device number n in the list, from 0. -1 = end
    int  (*pci_device)(uint32_t n, struct pci_info *info);
    int  (*usb_device)(uint32_t n, struct usb_info *info);
    int  (*net_device)(uint32_t n, struct net_info *info);
    // Packets as they are on the cable, from the address of the receiver on.
    // Neither waits. receive returns the size, 0 = none there. Errors: ERR_...
    int  (*net_send)(uint32_t n, const void *data, uint32_t size);
    int  (*net_receive)(uint32_t n, void *data, uint32_t room);
    // Memory not needed by the kernel, the programs and the RAM disk
    void (*free_memory)(uint64_t *start, uint64_t *end);
    // Transfer blocks of 512 bytes, 0 = OK. Many at once are much faster than each one
    // alone. After an error some of them can have been transferred
    int  (*read_blocks)(int dev, uint32_t block, uint32_t count, void *buf);
    int  (*write_blocks)(int dev, uint32_t block, uint32_t count, const void *buf);
    int  (*column)(void);       // column of the cursor, 80 = line is full
    int  (*graphics)(int mode); // see console.h, returns the old mode
    void (*draw)(const struct image *image);            // only in mode 1
    void (*draw_picture)(const struct picture *picture);  // only on the large screen
    void (*screen_size)(struct screen_size *size);      // now, 0 = there is none
    int  (*mouse)(struct mouse_event *event);   // as function 11Fh
    int  (*read_text)(uint16_t *cells);         // get text from the screen
    void (*symbol)(uint8_t c);  // print the symbol, also of control characters
    // Images of the characters, see console.h
    void (*set_glyphs)(unsigned first, unsigned count, const uint8_t *glyphs);
    void (*get_glyphs)(uint8_t *glyphs);
    // Let another core begin at core_entry, 0 = OK, see core.h
    int  (*start_core)(unsigned n);
};

// The BIOS of this model, bios_select() chooses it. That has to happen before
// anything else
extern struct bios bios;
extern const struct bios bios_pi4, bios_pi5;
void bios_select(void);

// Read a register that may not exist: 1 = read, 0 = not there
int probe_read(uintptr_t address, uint32_t *value);
// Call a function of the firmware in EL3 (SMC), ERR_NOT_FOUND = there is none
int64_t firmware_call(uint64_t function, uint64_t x, uint64_t y, uint64_t z);

// Output of the kernel, also into the messages for dmesg, see log.h. While a
// program is running, it would disturb the screen. So with print_later(1) we collect
// everything and show it as soon as COMMAND.COM waits for a command
#define WAITING_SERIAL 1        // nothing for the screen
#define WAITING_SCREEN 2
void print_later(int on);
int  print_waiting(void);           // is anything waiting? 0 or WAITING_...
void print_collected(void);         // and show it now
void print_collected_serial(void);  // the same for WAITING_SERIAL, then repeat the
                                    // line with the cursor there
void print_now(void);               // after a crash: do not wait any longer
void print(const char *s);
void print_hex(uint32_t v);                 // always 8 digits
void print_digits(uint32_t v, int digits);  // hexadecimal, lower case
void print_decimal(uint32_t v);              // decimal


