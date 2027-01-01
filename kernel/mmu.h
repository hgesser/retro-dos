// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mmu.h: memory management and data cache

#pragma once
#include <stdint.h>

// What kind of memory this is
#define MMU_MEMORY 0    // RAM with cache, also for programs
#define MMU_CODE   1    // kernel code, only read and execute
#define MMU_SCREEN 2    // no cache, the processor may combine accesses
#define MMU_DEVICE 3    // registers: every access separately and in order

// Buffers that devices access themselves (DMA). They do not see our cache, so
// these variables are in pages of their own of type MMU_DEVICE
#define FOR_DEVICES(alignment) \
    __attribute__((aligned(alignment), section(".bss.devices")))
// The same for a variable that has to start at a multiple of more than 4096. They are
// together, otherwise there would be large gaps
#define LARGE_FOR_DEVICES(alignment) \
    __attribute__((aligned(alignment), section(".bss.devices.large")))

// Enter an area, the addresses stay the same. The limits must be divisible by
// 4096. Later entries replace earlier ones
void mmu_map(uint64_t start, uint64_t end, int kind);

// Switch on. It enters kernel code and FOR_DEVICES itself. Accessing anything
// outside all areas raises an exception afterwards. keep = 1: the firmware is
// still using memory of its own through the caches, do not destroy that
void mmu_start(int keep);

// Programs must not touch this part of their memory, any access is an exception. Once for each
// program (owner), 0 = OK, otherwise ERR_... It needs memory of this program
int  mmu_protect(unsigned owner, uint64_t start, uint64_t size);
void mmu_unprotect(unsigned owner);             // before its memory belongs to others
int  mmu_protected(unsigned owner, uint64_t address);

// After loading a program: its instructions are only in the data cache so far,
// but they are fetched through the instruction cache
void mmu_code_loaded(uint64_t start, uint64_t size);
