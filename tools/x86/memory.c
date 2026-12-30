// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// memory.c: divides up the memory of the x86 program
//
// As in MS-DOS, every block is preceded by a control block of 16 bytes, some
// programs look at them: 'M' (or 'Z' for the last one), the owner (0 = free)
// and the size in paragraphs

#include "x86.h"

unsigned memory_first = 0x0080;     // before that: vectors and BIOS data

static int      type(unsigned mcb)  { return read8(mcb, 0); }
static unsigned owner(unsigned mcb) { return read16(mcb, 1); }
static unsigned size(unsigned mcb)  { return read16(mcb, 3); }
static unsigned next(unsigned mcb)  { return mcb + 1 + size(mcb); }

static int is_valid(unsigned mcb)
{
    return mcb < MEMORY_TOP && (type(mcb) == 'M' || type(mcb) == 'Z')
           && next(mcb) <= MEMORY_TOP;
}

static void set(unsigned mcb, int type, unsigned owner, unsigned size)
{
    write8(mcb, 0, type);
    write16(mcb, 1, owner);
    write16(mcb, 3, size);
}

void memory_init(void)
{
    set(memory_first, 'Z', 0, MEMORY_TOP - memory_first - 1);
}

// Add the free blocks that follow
static void merge(unsigned mcb)
{
    while (type(mcb) == 'M' && is_valid(next(mcb)) && owner(next(mcb)) == 0) {
        unsigned n = next(mcb);
        set(mcb, type(n), owner(mcb), size(mcb) + 1 + size(n));
    }
}

// Shorten a block, the rest becomes a free one
static void cut(unsigned mcb, unsigned wanted)
{
    if (size(mcb) <= wanted) return;
    unsigned rest = size(mcb) - wanted - 1;
    int last = type(mcb);
    set(mcb, 'M', owner(mcb), wanted);
    set(next(mcb), last, 0, rest);
    merge(next(mcb));
}

unsigned memory_get(unsigned wanted, unsigned new_owner, unsigned *largest)
{
    *largest = 0;
    for (unsigned m = memory_first; is_valid(m); m = next(m)) {
        if (owner(m) == 0) {
            merge(m);
            if (size(m) >= wanted) {
                cut(m, wanted);
                write16(m, 1, new_owner);
                return m + 1;
            }
            if (size(m) > *largest) *largest = size(m);
        }
        if (type(m) == 'Z') break;
    }
    return 0;
}

// Control block of a segment, 0 = there is no such block
static unsigned find(unsigned segment)
{
    for (unsigned m = memory_first; is_valid(m); m = next(m)) {
        if (m + 1 == segment) return owner(m) ? m : 0;
        if (type(m) == 'Z') break;
    }
    return 0;
}

int memory_release(unsigned segment)
{
    unsigned m = find(segment);
    if (!m) return DOS_BLOCK;
    write16(m, 1, 0);
    merge(m);
    return 0;
}

int memory_resize(unsigned segment, unsigned wanted, unsigned *largest)
{
    unsigned m = find(segment);
    *largest = 0;
    if (!m) return DOS_BLOCK;
    merge(m);
    *largest = size(m);                 // stays that large if it does not fit
    if (size(m) < wanted) return DOS_MEMORY;
    cut(m, wanted);
    return 0;
}

void memory_owner(unsigned segment, unsigned new_owner)
{
    write16(segment - 1, 1, new_owner);
}
