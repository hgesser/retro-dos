// Retro-DOS, C-Bibliothek
// string.c: Zeichenketten. memcpy und memset stehen in lib.c

#include <ctype.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// sonst macht GCC aus den Schleifen Aufrufe derselben Funktion
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

void *memmove(void *dst, const void *src, size_t n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;
    // Große Blöcke in Schritten von 8 Bytes, wenn beide Adressen passen
    if (d < s && (((uintptr_t)d | (uintptr_t)s) & 7) == 0)
        for (; n >= 8; n -= 8, d += 8, s += 8)
            *(uint64_t *)d = *(const uint64_t *)s;
    if (d < s) while (n--) *d++ = *s++;
    else       while (n--) d[n] = s[n];
    return dst;
}

int memcmp(const void *a, const void *b, size_t n)
{
    const uint8_t *x = a, *y = b;
    for (; n--; x++, y++)
        if (*x != *y) return *x - *y;
    return 0;
}

void *memchr(const void *s, int c, size_t n)
{
    const uint8_t *p = s;
    for (; n--; p++)
        if (*p == (uint8_t)c) return (void *)p;
    return 0;
}

size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n]) n++;
    return n;
}

char *strcpy(char *dst, const char *src)
{
    char *d = dst;
    while ((*d++ = *src++))
        ;
    return dst;
}

char *strncpy(char *dst, const char *src, size_t n)
{
    size_t i = 0;
    for (; i < n && src[i]; i++) dst[i] = src[i];
    for (; i < n; i++) dst[i] = 0;
    return dst;
}

char *strcat(char *dst, const char *src)
{
    strcpy(dst + strlen(dst), src);
    return dst;
}

char *strncat(char *dst, const char *src, size_t n)
{
    char *d = dst + strlen(dst);
    while (n-- && *src) *d++ = *src++;
    *d = 0;
    return dst;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return (uint8_t)*a - (uint8_t)*b;
}

int strncmp(const char *a, const char *b, size_t n)
{
    for (; n--; a++, b++)
        if (*a != *b || *a == 0) return (uint8_t)*a - (uint8_t)*b;
    return 0;
}

int stricmp(const char *a, const char *b)
{
    return strnicmp(a, b, SIZE_MAX);
}

int strnicmp(const char *a, const char *b, size_t n)
{
    for (; n--; a++, b++) {
        int x = tolower((uint8_t)*a), y = tolower((uint8_t)*b);
        if (x != y || x == 0) return x - y;
    }
    return 0;
}

char *strchr(const char *s, int c)
{
    for (;; s++) {
        if (*s == (char)c) return (char *)s;
        if (*s == 0) return 0;
    }
}

char *strrchr(const char *s, int c)
{
    const char *found = 0;
    for (;; s++) {
        if (*s == (char)c) found = s;
        if (*s == 0) return (char *)found;
    }
}

char *strstr(const char *s, const char *what)
{
    size_t n = strlen(what);
    for (;; s++) {
        if (strncmp(s, what, n) == 0) return (char *)s;
        if (*s == 0) return 0;
    }
}

size_t strspn(const char *s, const char *set)
{
    size_t n = 0;
    while (s[n] && strchr(set, s[n])) n++;
    return n;
}

size_t strcspn(const char *s, const char *set)
{
    size_t n = 0;
    while (s[n] && !strchr(set, s[n])) n++;
    return n;
}

char *strpbrk(const char *s, const char *set)
{
    s += strcspn(s, set);
    return *s ? (char *)s : 0;
}

char *strtok(char *s, const char *set)
{
    static char *rest = 0;
    if (s) rest = s;
    if (!rest) return 0;
    char *word = rest + strspn(rest, set);
    if (*word == 0) {
        rest = 0;
        return 0;
    }
    char *end = word + strcspn(word, set);
    rest = *end ? end + 1 : 0;
    *end = 0;
    return word;
}

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    return copy ? memcpy(copy, s, n) : 0;
}

char *strupr(char *s)
{
    for (char *p = s; *p; p++) *p = toupper((uint8_t)*p);
    return s;
}

char *strlwr(char *s)
{
    for (char *p = s; *p; p++) *p = tolower((uint8_t)*p);
    return s;
}

char *strndup(const char *s, size_t n)
{
    size_t length = 0;
    while (length < n && s[length]) length++;
    char *copy = malloc(length + 1);
    if (!copy) return 0;
    memcpy(copy, s, length);
    copy[length] = 0;
    return copy;
}
