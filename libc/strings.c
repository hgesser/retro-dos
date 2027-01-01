// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// strings.c: strings, what Unix has beyond the C standard

#include <stdint.h>
#include <string.h>

size_t strnlen(const char *s, size_t n)
{
    size_t length = 0;
    while (length < n && s[length]) length++;
    return length;
}

char *stpcpy(char *dst, const char *src)
{
    while ((*dst = *src++)) dst++;
    return dst;
}

char *strtok_r(char *s, const char *set, char **rest)
{
    if (!s) s = *rest;
    s += strspn(s, set);
    *rest = s + strcspn(s, set);
    if (*rest == s) return 0;
    if (**rest) *(*rest)++ = 0;
    return s;
}

char *strsep(char **rest, const char *set)
{
    char *s = *rest;
    if (!s) return 0;
    *rest = strpbrk(s, set);
    if (*rest) *(*rest)++ = 0;
    return s;
}

int strcoll(const char *a, const char *b) { return strcmp(a, b); }

void *memmem(const void *data, size_t size, const void *what, size_t n)
{
    const char *s = data;
    for (; size >= n; s++, size--)
        if (memcmp(s, what, n) == 0) return (void *)s;
    return 0;
}

void *memrchr(const void *s, int c, size_t n)
{
    const uint8_t *p = s;
    while (n-- > 0)
        if (p[n] == (uint8_t)c) return (void *)&p[n];
    return 0;
}

void *memccpy(void *dst, const void *src, int c, size_t n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (n-- > 0)
        if ((*d++ = *s++) == (uint8_t)c) return d;
    return 0;
}
