// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// timer.c: measure and wait for short times

#include "timer.h"

uint64_t micros(void)
{
    uint64_t t, frequency;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(t));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return t / frequency * 1000000 + t % frequency * 1000000 / frequency;
}

void wait(uint32_t us)
{
    uint64_t start = micros();
    while (micros() - start < us)
        ;
}
