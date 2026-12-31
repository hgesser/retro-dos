// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// memory.h: memory that programs request in addition to their own slot

#pragma once
#include <stdint.h>

// Address of a free area, divisible by 4096. 0 = no room
uint64_t memory_allocate(uint64_t bytes);
int      memory_free(uint64_t address);         // 0 = OK
uint64_t memory_used(void);                     // bytes of all programs together
void     memory_free_all(unsigned owner);       // everything of one program
