// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// memory.c: memory for programs that need more than their 2 MB
//
// Depending on the model, several hundred MB lie idle behind the RAM disk. We
// only keep a list of the areas given out. When a program ends, we get its
// areas back automatically

#include "bdos.h"
#include "bios.h"
#include "memory.h"

#define MAX_BLOCKS 512
#define PAGE       4096UL

static struct block {
    uint64_t start, end;        // end = 0: entry is free
    unsigned owner;             // number of the program
} blocks[MAX_BLOCKS];

// An area in use that touches this one, 0 = none
static struct block *conflict(uint64_t start, uint64_t end)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && start < b->end && end > b->start) return b;
    return 0;
}

uint64_t memory_allocate(uint64_t bytes)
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
    *entry = (struct block){ start, start + bytes, exec_level() };
    return start;
}

int memory_free(uint64_t address)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && b->start == address && b->owner == exec_level()) {
            b->end = 0;
            return 0;
        }
    return ERR_INVALID;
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
