// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// memory.h: memory that programs request in addition to their own slot

#pragma once
#include <stdint.h>

// Address of a free area, divisible by 4096. 0 = no room
uint64_t memory_allocate(uint64_t bytes);
int      memory_free(uint64_t address);         // 0 = OK
uint64_t memory_used(void);                     // bytes of all programs together
// The same for the kernel itself. No program can give this back
#define MEMORY_KERNEL 1000
uint64_t memory_allocate_for(unsigned owner, uint64_t bytes);
void     memory_release(uint64_t address);

// For fork.c: bytes in the areas of the running program without the one at address except,
// copy them to another place and back, and free what only the child has
uint64_t memory_size(uint64_t except);
void     memory_save(uint8_t *to, uint64_t except);
void     memory_restore(const uint8_t *from, uint64_t except);
void     memory_end_fork(void);

void     memory_free_all(unsigned owner);       // everything of one program
