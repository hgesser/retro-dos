// Retro-DOS, C-Bibliothek
// malloc.c: Speicher verteilen
//
// Die Blöcke liegen lückenlos hintereinander, vor jedem steht seine
// Größe. malloc nimmt den ersten freien, der groß genug ist

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

struct block {
    size_t size;                    // ohne diesen Kopf, durch 16 teilbar
    size_t used;
};

static char *heap, *heap_end;

static struct block *next(struct block *b)
{
    return (struct block *)((char *)(b + 1) + b->size);
}

static int is_end(struct block *b)
{
    return (char *)b >= heap_end;
}

void __heap_init(char *start, char *end)
{
    heap     = (char *)(((uintptr_t)start + 15) & ~15UL);
    heap_end = (char *)((uintptr_t)end & ~15UL);
    struct block *b = (struct block *)heap;
    b->size = heap_end - heap - sizeof *b;
    b->used = 0;
}

// freie Nachbarn dahinter dazunehmen
static void merge(struct block *b)
{
    for (struct block *n = next(b); !is_end(n) && !n->used; n = next(b))
        b->size += sizeof *n + n->size;
}

// Block auf size kürzen, wenn sich der Rest lohnt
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

void *malloc(size_t size)
{
    if (size < (size_t)(heap_end - heap)) {
        size = round_up(size);
        for (struct block *b = (struct block *)heap; !is_end(b); b = next(b)) {
            if (b->used) continue;
            merge(b);
            if (b->size < size) continue;
            split(b, size);
            b->used = 1;
            return b + 1;
        }
    }
    errno = ENOMEM;
    return 0;
}

void free(void *p)
{
    if (p) ((struct block *)p - 1)->used = 0;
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
    if (size >= (size_t)(heap_end - heap)) {
        errno = ENOMEM;
        return 0;
    }
    struct block *b = (struct block *)p - 1;
    size_t old = b->size;
    size = round_up(size);
    if (b->size < size) merge(b);           // vielleicht ist dahinter Platz
    if (b->size >= size) {
        split(b, size);
        return p;
    }
    void *copy = malloc(size);
    if (!copy) {
        split(b, old);
        return 0;
    }
    memcpy(copy, p, old);
    free(p);
    return copy;
}

size_t coreleft(void)
{
    size_t n = 0;
    for (struct block *b = (struct block *)heap; !is_end(b); b = next(b))
        if (!b->used) n += b->size;
    return n;
}
