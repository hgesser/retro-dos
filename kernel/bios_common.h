// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios_common.h: the parts of the BIOS that are the same on all Pi models

#pragma once
#include <stdint.h>

// ---- Console: screen, USB keyboard and serial ports ----

void common_conout(char c);
void common_screen_put(char c);      // only the screen, not the serial ports
void common_symbol(uint8_t c);
int  common_conready(void);
char common_conin(void);

// ---- Memory ----

// The kernel begins here. On the Pi 5 the memory below belongs to a part of the
// firmware that keeps running (Arm Trusted Firmware). The Pi 4 does not use it either,
// so that accesses through empty pointers raise an exception on all models
#define MEMORY_START 0x80000UL

// RAM disk: the firmware loads disk.img here
#define RAMDISK_BASE 0x08000000UL   // must match config.txt and the Makefile
#define BLOCK_SIZE   512
#define RAMDISK_SIZE 0x04000000UL   // 64 MB

// Ask the firmware where the memory for the processor ends, below 1 GB. The
// part above belongs to the graphics processor, including the screen. The result
// is at most limit
uint64_t common_memory_end(uint64_t limit);
// Take memory from the end of what programs get. Only before mmu_start(). size
// must be a power of two, the result is divisible by it
uint64_t common_reserve(uint64_t size);
void common_free_memory(uint64_t *start, uint64_t *end);

// For all media, see bios.h
int  common_read_blocks(int dev, uint32_t block, uint32_t count, void *buf);
int  common_write_blocks(int dev, uint32_t block, uint32_t count, const void *buf);

// SD card. find = identify it, returns the result of sd_init(). power = switch
// its power on or off
struct sd_slot {
    int  (*find)(void);
    void (*power)(int on);
};
int  common_sd_find(const struct sd_slot *slot);
void common_sd_error(int level);    // report which command has failed, see log.h
void common_sd_poll(const struct sd_slot *slot);
uint32_t common_sd_medium(void);    // number of the card, 0 = none

// Ask the firmware for our address on the network, 6 bytes. 1 = found
int  common_find_mac(uint8_t *mac);
void common_print_mac(const uint8_t *mac);

void common_full_speed(void);       // let the processor run as fast as it may
void common_print_speed(void);      // current clock of the processor
