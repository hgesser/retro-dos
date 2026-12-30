// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// rng.h: random numbers from the hardware, type Broadcom RNG200. All models have it

#pragma once
#include <stdint.h>

void rng_open(uintptr_t base);      // address of the registers
// Fill data with random bytes. 0 = OK, ERR_NOT_FOUND = there is no generator, or it
// does not work. Then data must not be used
int  rng_read(void *data, uint32_t size);
