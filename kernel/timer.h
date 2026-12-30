// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// timer.h: measure and wait for short times

#pragma once
#include <stdint.h>

uint64_t micros(void);          // microseconds since power-on
void     wait(uint32_t us);     // wait this many microseconds
