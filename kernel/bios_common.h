// Retro-DOS
// bios_common.h: the parts of the BIOS that are the same on all Pi models

#pragma once
#include <stdint.h>

// ---- Console: screen, USB keyboard and serial ports ----

void common_conout(char c);
void common_symbol(uint8_t c);
int  common_conready(void);
char common_conin(void);

// ---- Memory ----

// RAM disk: the firmware loads disk.img here
#define RAMDISK_BASE 0x08000000UL   // must match config.txt and the Makefile
#define BLOCK_SIZE   512
#define RAMDISK_SIZE 0x04000000UL   // 64 MB

// Ask the firmware where the memory for the processor ends, below 1 GB. The
// part above belongs to the graphics processor, including the screen. The result
// is at most limit
uint64_t common_memory_end(uint64_t limit);
void common_free_memory(uint64_t *start, uint64_t *end);

int  ramdisk_read(uint32_t block, void *buf);
int  ramdisk_write(uint32_t block, const void *buf);

void common_print_speed(void);      // current clock of the processor
