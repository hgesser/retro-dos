// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// stdlib.c: numbers, sorting and searching

#include <ctype.h>
#include <errno.h>
#include <libintl.h>
#include <limits.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

void abort(void)
{
    const char *text = _("Program aborted");
    bdos_call3(0x40, HANDLE_ERR, (uint64_t)text, strlen(text));
    bdos_call3(0x40, HANDLE_ERR, (uint64_t)"\r\n", 2);
    asm volatile("brk %0" : : "i"(BRK_ABORT));  // the kernel shows who called us
    _exit(EXIT_ABORT);
}

static int digit(char c)
{
    if (isdigit(c)) return c - '0';
    if (isalpha(c)) return tolower(c) - 'a' + 10;
    return 99;
}

// Absolute value to *n, returns 1 for a minus sign. *overflow = number too
// large
static int parse(const char *s, char **end, int base, unsigned long *n,
                 int *overflow)
{
    const char *p = s;
    int minus = 0, any = 0;
    *n = 0;
    *overflow = 0;
    while (isspace((uint8_t)*p)) p++;
    if (*p == '-' || *p == '+') minus = *p++ == '-';
    if ((base == 0 || base == 16) && p[0] == '0'
        && (p[1] == 'x' || p[1] == 'X') && digit(p[2]) < 16) {
        p += 2;
        base = 16;
    }
    if (base == 0) base = *p == '0' ? 8 : 10;
    for (; digit(*p) < base; p++) {
        any = 1;
        if (__builtin_mul_overflow(*n, (unsigned long)base, n)
            || __builtin_add_overflow(*n, (unsigned long)digit(*p), n))
            *overflow = 1;
    }
    if (end) *end = (char *)(any ? p : s);
    return minus;
}

unsigned long strtoul(const char *s, char **end, int base)
{
    unsigned long n;
    int overflow, minus = parse(s, end, base, &n, &overflow);
    if (overflow) {
        errno = ERANGE;
        return ULONG_MAX;
    }
    return minus ? -n : n;
}

long strtol(const char *s, char **end, int base)
{
    unsigned long n;
    int overflow, minus = parse(s, end, base, &n, &overflow);
    if (overflow || n > (unsigned long)LONG_MAX + minus) {
        errno = ERANGE;
        return minus ? LONG_MIN : LONG_MAX;
    }
    return (long)(minus ? -n : n);
}

int  atoi(const char *s) { return (int)strtol(s, 0, 10); }
long atol(const char *s) { return strtol(s, 0, 10); }

int    abs(int n)           { return n < 0 ? -n : n; }
long   labs(long n)         { return n < 0 ? -n : n; }
div_t  div(int a, int b)    { return (div_t){ a / b, a % b }; }
ldiv_t ldiv(long a, long b) { return (ldiv_t){ a / b, a % b }; }

static uint32_t random_state = 1;

void srand(unsigned seed)
{
    random_state = seed;
}

int rand(void)
{
    random_state = random_state * 1103515245 + 12345;
    return random_state >> 16 & RAND_MAX;
}

char *ultoa(unsigned long n, char *buf, int base)
{
    char tmp[65];
    int i = 0;
    char *p = buf;
    do {
        tmp[i++] = "0123456789abcdefghijklmnopqrstuvwxyz"[n % base];
        n /= base;
    } while (n > 0);
    while (i > 0) *p++ = tmp[--i];
    *p = 0;
    return buf;
}

char *ltoa(long n, char *buf, int base)
{
    if (n >= 0 || base != 10) return ultoa((unsigned long)n, buf, base);
    buf[0] = '-';
    ultoa(-(unsigned long)n, buf + 1, base);
    return buf;
}

char *itoa(int n, char *buf, int base)
{
    return base == 10 ? ltoa(n, buf, base) : ultoa((unsigned)n, buf, base);
}

// Heapsort: needs no additional memory and does not get slow for any order
static void swap(char *a, char *b, size_t size)
{
    while (size--) {
        char c = *a;
        *a++ = *b;
        *b++ = c;
    }
}

static void sift_down(char *base, size_t i, size_t count, size_t size,
                      int (*compare)(const void *, const void *))
{
    for (;;) {
        size_t child = 2 * i + 1;
        if (child >= count) return;
        if (child + 1 < count
            && compare(base + child * size, base + (child + 1) * size) < 0)
            child++;
        if (compare(base + i * size, base + child * size) >= 0) return;
        swap(base + i * size, base + child * size, size);
        i = child;
    }
}

void qsort(void *base, size_t count, size_t size,
           int (*compare)(const void *, const void *))
{
    for (size_t i = count / 2; i-- > 0; )
        sift_down(base, i, count, size, compare);
    while (count > 1) {
        count--;
        swap(base, (char *)base + count * size, size);
        sift_down(base, 0, count, size, compare);
    }
}

void *bsearch(const void *key, const void *base, size_t count, size_t size,
              int (*compare)(const void *, const void *))
{
    const char *p = base;
    while (count > 0) {
        const char *middle = p + count / 2 * size;
        int r = compare(key, middle);
        if (r == 0) return (void *)middle;
        if (r > 0) {
            p = middle + size;
            count--;
        }
        count /= 2;
    }
    return 0;
}
