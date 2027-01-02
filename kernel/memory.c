// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// memory.c: memory for programs that need more than their 2 MB
//
// Depending on the model, several hundred MB lie idle behind the RAM disk. We
// only keep a list of the areas given out. When a program ends, we get its
// areas back automatically

#include "bdos.h"
#include "bios.h"
#include "fork.h"
#include "memory.h"
#include "mmu.h"

#define MAX_BLOCKS 512
#define PAGE       4096UL

static struct block {
    uint64_t start, end;        // end = 0: entry is free
    unsigned owner;             // number of the program
    unsigned depth;             // and which copy of it, see fork.c
} blocks[MAX_BLOCKS];

// An area in use that touches this one, 0 = none
static struct block *conflict(uint64_t start, uint64_t end)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && start < b->end && end > b->start) return b;
    return 0;
}

uint64_t memory_allocate_for(unsigned owner, uint64_t bytes)
{
    uint64_t start, limit;
    bios.free_memory(&start, &limit);
    start = (start + PAGE - 1) & ~(PAGE - 1);
    if (bytes == 0 || start >= limit || bytes > limit - start) return 0;
    bytes = (bytes + PAGE - 1) & ~(PAGE - 1);

    struct block *entry = blocks, *b;
    while (entry < blocks + MAX_BLOCKS && entry->end) entry++;
    if (entry == blocks + MAX_BLOCKS) return 0;

    // Take the first gap that is large enough
    while ((b = conflict(start, start + bytes))) start = b->end;
    if (start + bytes > limit) return 0;
    *entry = (struct block){ start, start + bytes, owner, fork_depth() };
    return start;
}

uint64_t memory_allocate(uint64_t bytes)
{
    return memory_allocate_for(exec_level(), bytes);
}

int memory_free(uint64_t address)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && b->start == address && b->owner == exec_level()) {
            // The parent still needs what it had before fork()
            if (b->depth == fork_depth()) b->end = 0;
            return 0;
        }
    return ERR_INVALID;
}

void memory_release(uint64_t address)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && b->start == address && b->owner == MEMORY_KERNEL) b->end = 0;
}

// ---- For fork.c ----

void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n);      // lib.c

static int is_copied(const struct block *b, uint64_t except)
{
    return b->end && b->owner == exec_level() && b->start != except;
}

uint64_t memory_size(uint64_t except)
{
    uint64_t sum = 0;
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (is_copied(b, except)) sum += b->end - b->start;
    return sum;
}

void memory_save(uint8_t *to, uint64_t except)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (is_copied(b, except)) {
            memcpy(to, (void *)b->start, b->end - b->start);
            to += b->end - b->start;
        }
}

// Only after memory_end_fork(), so the areas are the same as before, and in the same order
void memory_restore(const uint8_t *from, uint64_t except)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (is_copied(b, except)) {
            memcpy((void *)b->start, from, b->end - b->start);
            mmu_code_loaded(b->start, b->end - b->start);       // it could be code
            from += b->end - b->start;
        }
}

void memory_end_fork(void)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->owner == exec_level() && b->depth == fork_depth()) b->end = 0;
}

uint64_t memory_used(void)
{
    uint64_t sum = 0;
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end) sum += b->end - b->start;
    return sum;
}

void memory_free_all(unsigned owner)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->owner == owner) b->end = 0;
}
