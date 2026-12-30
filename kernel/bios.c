// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios.c: find out the Pi model and choose its BIOS

#include "bios.h"

#define CORTEX_A76 0xD0B        // Pi 5 and 500. Pi 4, 400 and QEMU: A72, 0xD08

struct bios bios;

void bios_select(void)
{
    // The processor itself tells its type. We must not look anywhere else yet,
    // because all other registers are at different addresses
    uint64_t midr;
    asm volatile("mrs %0, midr_el1" : "=r"(midr));
    bios = (midr >> 4 & 0xFFF) == CORTEX_A76 ? bios_pi5 : bios_pi4;
}
