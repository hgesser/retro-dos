// Retro-DOS
// lib.c: Funktionen, die GCC auch ohne C-Bibliothek voraussetzt,
// zum Beispiel beim Kopieren ganzer Strukturen

#include <stddef.h>
#include <stdint.h>

// sonst macht GCC aus den Schleifen wieder Aufrufe von memcpy
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

void *memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (n--)
        *d++ = *s++;
    return dst;
}

void *memset(void *dst, int value, size_t n)
{
    uint8_t *d = dst;
    while (n--)
        *d++ = (uint8_t)value;
    return dst;
}
