// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// malloc.c: hand out memory
//
// The blocks follow each other without gaps, each preceded by its size. The free ones
// are also in lists, sorted by size, so that malloc finds one quickly, no matter how
// many there are. When the 2 MB of the program are full, more comes from the BDOS:
// large blocks one by one, for the small ones another area that is divided in the
// same way

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

struct block {
    size_t   size;                  // without this header, divisible by 16
    uint32_t used;
    uint32_t before;                // size of the one before / 16, 0 = first one
};

struct links {                      // what a free block contains
    struct block *next, *prev;      // in the list of its size
};

#define FROM_BDOS 2                 // values for used: a single block
#define END       3                 // the area ends here
#define BIG       0x10000           // from here on worth its own block
#define AREAS     24
#define AREA_SIZE 0x100000          // 1 MB, each further one gets larger
#define LISTS     128

static struct block *areas[AREAS];  // the first one is in the program itself
static int           area_count;
static struct block *lists[LISTS];
static uint64_t      filled[LISTS / 64];    // one bit per list: not empty

// ---- Lists of the free blocks ----

static struct links *links(struct block *b)
{
    return (struct links *)(b + 1);
}

// The first 32 lists are for one size each. Above that there are four for every power
// of two, the last one is for everything beyond
static int list_for(size_t size)
{
    size_t n = size / 16;
    if (n < 32) return n;
    int power = 63 - __builtin_clzl(n);
    int list = 32 + (power - 5) * 4 + (n >> (power - 2) & 3);
    return list < LISTS ? list : LISTS - 1;
}

static void put(struct block *b)
{
    int list = list_for(b->size);
    b->used = 0;
    *links(b) = (struct links){ lists[list], 0 };
    if (lists[list]) links(lists[list])->prev = b;
    lists[list] = b;
    filled[list / 64] |= 1UL << list % 64;
}

static void take(struct block *b)
{
    int list = list_for(b->size);
    struct links l = *links(b);
    if (l.next) links(l.next)->prev = l.prev;
    if (l.prev) links(l.prev)->next = l.next;
    else        lists[list] = l.next;
    if (!lists[list]) filled[list / 64] &= ~(1UL << list % 64);
}

static struct block *find(size_t size)
{
    int list = list_for(size);
    // Here some may be too small
    for (struct block *b = lists[list]; b; b = links(b)->next)
        if (b->size >= size) return b;
    // In the lists after it all are large enough
    for (list++; list < LISTS; list = (list / 64 + 1) * 64) {
        uint64_t rest = filled[list / 64] >> list % 64;
        if (rest) return lists[list + __builtin_ctzl(rest)];
    }
    return 0;
}

// ---- Areas ----

static struct block *next(struct block *b)
{
    return (struct block *)((char *)(b + 1) + b->size);
}

static int is_end(struct block *b)
{
    return b->used == END;
}

static void set_size(struct block *b, size_t size)
{
    b->size = size;
    next(b)->before = size / 16;
}

static void add_area(uintptr_t start, uintptr_t end)
{
    start = (start + 15) & ~15UL;
    end  &= ~15UL;
    struct block *b = (struct block *)start;
    b->before = 0;
    set_size(b, end - start - 2 * sizeof *b);
    next(b)->size = 0;
    next(b)->used = END;
    put(b);
    areas[area_count++] = b;
}

void __heap_init(char *start, char *end)
{
    add_area((uintptr_t)start, (uintptr_t)end);
}

static int more_memory(void)
{
    if (area_count == AREAS) return 0;
    size_t size = (size_t)AREA_SIZE << (area_count < 5 ? area_count - 1 : 4);
    uint64_t start = bdos_call(0x48, size);
    if (start) add_area(start, start + size);
    return start != 0;
}

// Add the block after this one if it is free
static void merge(struct block *b)
{
    struct block *n = next(b);
    if (n->used) return;                    // also at the end
    take(n);
    set_size(b, b->size + sizeof *n + n->size);
}

// Shorten a block in use to size if the rest is worth it
static void split(struct block *b, size_t size)
{
    if (b->size < size + sizeof *b + 16) return;
    size_t rest = b->size - size - sizeof *b;
    set_size(b, size);
    struct block *n = next(b);
    n->used = 1;
    set_size(n, rest);
    merge(n);
    put(n);
}

static size_t round_up(size_t size)
{
    return size == 0 ? 16 : (size + 15) & ~15UL;
}

static void *malloc_big(size_t size)
{
    if (size < BIG) return 0;
    struct block *b = (struct block *)bdos_call(0x48, size + sizeof *b);
    if (!b) return 0;
    b->size = size;
    b->used = FROM_BDOS;
    return b + 1;
}

static void *malloc_small(size_t size)
{
    struct block *b = find(size);
    if (!b) return 0;
    take(b);
    b->used = 1;
    split(b, size);
    return b + 1;
}

void *malloc(size_t size)
{
    void *p = 0;
    if (size <= SIZE_MAX / 2) {
        size = round_up(size);
        p = malloc_small(size);
        if (!p) p = malloc_big(size);
        if (!p && size < BIG && more_memory()) p = malloc_small(size);
    }
    if (!p) errno = ENOMEM;
    return p;
}

void free(void *p)
{
    if (!p) return;
    struct block *b = (struct block *)p - 1;
    if (b->used == FROM_BDOS) {
        bdos_call(0x49, (uint64_t)b);
    } else if (b->used == 1) {
        merge(b);
        if (b->before) {
            struct block *a = (struct block *)((char *)b - b->before * 16UL) - 1;
            if (!a->used) {
                take(a);
                set_size(a, a->size + sizeof *b + b->size);
                b = a;
            }
        }
        put(b);
    }
}

void *calloc(size_t count, size_t size)
{
    size_t bytes;
    if (__builtin_mul_overflow(count, size, &bytes)) {
        errno = ENOMEM;
        return 0;
    }
    void *p = malloc(bytes);
    return p ? memset(p, 0, bytes) : 0;
}

void *realloc(void *p, size_t size)
{
    if (!p) return malloc(size);
    struct block *b = (struct block *)p - 1;
    size_t old = b->size;
    if (b->used == FROM_BDOS) {
        if (size <= old) return p;
    } else if (size <= SIZE_MAX / 2) {
        size = round_up(size);
        if (b->size < size) merge(b);       // maybe there is room after it
        if (b->size >= size) {
            split(b, size);
            return p;
        }
    }
    void *copy = malloc(size);
    if (!copy) {
        if (b->used != FROM_BDOS) split(b, old);
        return 0;
    }
    memcpy(copy, p, old);
    free(p);
    return copy;
}

size_t coreleft(void)
{
    size_t n = 0;
    for (int i = 0; i < area_count; i++)
        for (struct block *b = areas[i]; !is_end(b); b = next(b))
            if (!b->used) n += b->size;
    return n;
}
