// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// lib.c: functions that GCC expects even without a C library, for example when
// copying whole structures

#include <stddef.h>
#include <stdint.h>

// otherwise GCC turns the loops back into calls of memcpy
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

void *memcpy(void *dst, const void *src, size_t n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;
    // Large blocks in steps of 8 bytes, if both addresses allow it
    if (((uintptr_t)d - (uintptr_t)s) % 8 == 0) {
        for (; n > 0 && (uintptr_t)d % 8; n--)
            *d++ = *s++;
        for (; n >= 8; n -= 8, d += 8, s += 8)
            *(uint64_t *)d = *(const uint64_t *)s;
    }
    while (n--)
        *d++ = *s++;
    return dst;
}

void *memset(void *dst, int value, size_t n)
{
    uint8_t *d = dst;
    for (; n > 0 && (uintptr_t)d % 8; n--)
        *d++ = (uint8_t)value;
    for (; n >= 8; n -= 8, d += 8)
        *(uint64_t *)d = (uint8_t)value * 0x0101010101010101UL;
    while (n--)
        *d++ = (uint8_t)value;
    return dst;
}
