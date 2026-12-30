// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// rng.c: random numbers from the hardware, type Broadcom RNG200
//
// Registers as in Linux (drivers/char/hw_random/iproc-rng200.c). The numbers come
// from noise in the chip. It checks them itself and stops if they are not random

#include "bdos.h"
#include "bios.h"
#include "rng.h"
#include "timer.h"

#define REG(offset) (*(volatile uint32_t *)(rng + (offset)))
#define CONTROL     0x00
#define RESET       0x04
#define BITS_RESET  0x08
#define BITS        0x0C            // so many bits since the start
#define BITS_LIMIT  0x10
#define STATUS      0x18
#define DATA        0x20
#define COUNT       0x24            // lower 8 bits: words ready to be fetched

#define CONTROL_ON    0x1FFF
#define CONTROL_SPEED (3 << 13)     // 1 million bits per second
#define STATUS_BAD    (1u << 31 | 1u << 5)  // the checks have failed
// The first bits are not as random, so throw them away
#define WARM_UP       0x40000
#define TIMEOUT       1000000       // microseconds

static uintptr_t rng;               // 0 = none

void rng_open(uintptr_t base)
{
    uint32_t control;
    if (!probe_read(base + CONTROL, &control)) return;
    rng = base;
    if (control & CONTROL_ON) return;       // the firmware uses it, too
    REG(BITS_LIMIT) = WARM_UP;
    REG(COUNT) = 2 << 8;
    REG(CONTROL) = CONTROL_SPEED | CONTROL_ON;
}

static void restart(void)
{
    uint32_t control = REG(CONTROL);
    REG(CONTROL) = control & ~CONTROL_ON;
    REG(STATUS) = 0xFFFFFFFF;
    REG(BITS_RESET) |= 1;
    REG(RESET) |= 1;
    REG(RESET) &= ~1u;
    REG(BITS_RESET) &= ~1u;
    REG(CONTROL) = (control & ~CONTROL_ON) | CONTROL_ON;
}

int rng_read(void *data, uint32_t size)
{
    if (!rng) return ERR_NOT_FOUND;
    uint8_t *to = data;
    int restarted = 0;
    uint32_t last = 0;
    uint64_t start = micros();
    while (size > 0) {
        if (micros() - start > TIMEOUT) return ERR_NOT_FOUND;
        if (REG(STATUS) & STATUS_BAD) {
            if (restarted++) return ERR_NOT_FOUND;
            restart();
            continue;
        }
        if (REG(BITS) <= 16 || !(REG(COUNT) & 0xFF)) continue;
        uint32_t word = REG(DATA);
        // Twice the same is very unlikely. So this is not random but broken
        if (word == last) return ERR_NOT_FOUND;
        last = word;
        for (int i = 0; i < 4 && size > 0; i++, size--) *to++ = word >> 8 * i;
        start = micros();
    }
    return 0;
}
