// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// core.h: the second core of the processor and the lock of the kernel

#pragma once
#include <stdint.h>
#include "bdos.h"
#include "devices.h"

#define CORES 2                 // that we use, all models have 4

// Number of the core that asks
static inline unsigned core_number(void)
{
    uint64_t n;
    asm volatile("mrs %0, tpidr_el1" : "=r"(n));
    return n;
}

// Programs have levels, see exec.c. Every core has its own ones, so a level also tells
// the core. Memory, files and connections belong to a level
#define LEVELS          (CORES * (PROG_MAX + 1))
#define FIRST_LEVEL(core) ((core) * (PROG_MAX + 1))

// Only one core at a time works in the kernel. It has the lock from the beginning of an
// exception to its end. Whoever waits for something calls kernel_yield() in between.
// After that, everything that does not belong to the own program may be different
void kernel_lock(void);
void kernel_unlock(void);
void kernel_yield(void);

// For the BIOS: the others start at core_entry (start.S) without MMU and wait there until
// core_prepare() has been called
extern char core_entry[];
void core_prepare(uint64_t mair, uint64_t tcr, uint64_t ttbr);

void cores_start(void);                 // at the end of booting

// Functions 123h to 125h, see devices.h
int  core_run(const char *name, const char *args, const char *env);
int  core_info(uint32_t core, struct core_info *info);
int  core_stop(uint32_t core);
void core_wake(void);                   // look for something to do
int  core_stopped(void);                // shall the program on this core end?
// For texts that are used later. ERR_INVALID = too long
int  copy_text(char *to, const char *from, unsigned size);
void copy_environment(char *to, const char *from);      // to has ENV_SIZE bytes
// Programs on other cores have no screen, what they print becomes messages
void core_print(const char *s, uint64_t n);
