// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// port.c: functions that lwIP expects from the system

#include <stdlib.h>
#include <string.h>
#include "bios.h"
#include "lwip/sys.h"
#include "timer.h"

// otherwise GCC turns the loops back into calls of the same functions
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

uint32_t sys_now(void)
{
    return micros() / 1000;
}

// Good enough for numbers that must not always be the same
uint32_t lwip_random(void)
{
    static uint32_t state;
    state = (state ^ (uint32_t)micros()) * 1664525 + 1013904223;
    return state ^ state >> 15;
}

void lwip_problem(const char *message)
{
    print("lwIP: ");  print(message);  print("\r\n");
}

void *memmove(void *dst, const void *src, size_t n)
{
    unsigned char *d = dst;
    const unsigned char *s = src;
    if (d < s) return memcpy(dst, src, n);      // goes forward
    while (n--) d[n] = s[n];
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *x = a, *y = b;
    for (; n--; x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n--; a++, b++) {
        if (*a != *b) return (unsigned char)*a - (unsigned char)*b;
        if (!*a) break;
    }
    return 0;
}

int strcmp(const char *a, const char *b)
{
    return strncmp(a, b, (size_t)-1);
}

char *strstr(const char *s, const char *part)
{
    size_t n = strlen(part);
    for (;; s++) {
        if (strncmp(s, part, n) == 0) return (char *)s;
        if (!*s) return 0;
    }
}

int atoi(const char *s)
{
    int n = 0;
    while (*s >= '0' && *s <= '9') n = 10 * n + *s++ - '0';
    return n;
}
