// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// malloc.c: hand out memory
//
// The blocks follow each other without gaps, each preceded by its size. malloc
// takes the first free one that is large enough. When the 2 MB of the program
// are full, more comes from the BDOS: large blocks one by one, for the small
// ones another area that is divided in the same way

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

struct block {
    size_t size;                    // without this header, divisible by 16
    size_t used;
};

#define FROM_BDOS 2                 // values for used: a single block
#define END       3                 // the area ends here
#define BIG       0x10000           // from here on worth its own block
#define AREAS     24
#define AREA_SIZE 0x100000          // 1 MB, each further one gets larger

static struct block *areas[AREAS];  // the first one is in the program itself
static int           area_count;

static struct block *next(struct block *b)
{
    return (struct block *)((char *)(b + 1) + b->size);
}

static int is_end(struct block *b)
{
    return b->used == END;
}

static void add_area(uintptr_t start, uintptr_t end)
{
    start = (start + 15) & ~15UL;
    end  &= ~15UL;
    struct block *b = (struct block *)start;
    b->size = end - start - 2 * sizeof *b;
    b->used = 0;
    next(b)->size = 0;
    next(b)->used = END;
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

// add free neighbors that follow
static void merge(struct block *b)
{
    for (struct block *n = next(b); !is_end(n) && !n->used; n = next(b))
        b->size += sizeof *n + n->size;
}

// Shorten a block to size if the rest is worth it
static void split(struct block *b, size_t size)
{
    if (b->size < size + sizeof *b + 16) return;
    size_t rest = b->size - size - sizeof *b;
    b->size = size;
    next(b)->size = rest;
    next(b)->used = 0;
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

static void *malloc_from(struct block *b, size_t size)
{
    for (; !is_end(b); b = next(b)) {
        if (b->used) continue;
        merge(b);
        if (b->size < size) continue;
        split(b, size);
        b->used = 1;
        return b + 1;
    }
    return 0;
}

void *malloc(size_t size)
{
    void *p = 0;
    if (size <= SIZE_MAX / 2) {
        size = round_up(size);
        // The newest area is most likely to have something free
        for (int i = area_count - 1; i >= 0 && !p; i--)
            p = malloc_from(areas[i], size);
        if (!p) p = malloc_big(size);
        if (!p && size < BIG && more_memory())
            p = malloc_from(areas[area_count - 1], size);
    }
    if (!p) errno = ENOMEM;
    return p;
}

void free(void *p)
{
    if (!p) return;
    struct block *b = (struct block *)p - 1;
    if (b->used == FROM_BDOS) bdos_call(0x49, (uint64_t)b);
    else                      b->used = 0;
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
