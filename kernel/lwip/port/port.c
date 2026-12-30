// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// port.c: functions that lwIP expects from the system

#include <stdlib.h>
#include <string.h>
#include "bios.h"
#include "lwip/sys.h"
#include "rng.h"
#include "timer.h"

// otherwise GCC turns the loops back into calls of the same functions
#pragma GCC optimize ("no-tree-loop-distribute-patterns")

uint32_t sys_now(void)
{
    return micros() / 1000;
}

// ---- Numbers that others cannot guess ----

static uint64_t key[2];                 // secret, 0 = not there yet

static uint64_t rotate(uint64_t x, int n)
{
    return x << n | x >> (64 - n);
}

// SipHash-2-4 by Jean-Philippe Aumasson and Daniel J. Bernstein, for exactly 16
// bytes. Whoever does not know the key cannot tell the result
static uint64_t siphash(uint64_t a, uint64_t b)
{
    uint64_t v0 = key[0] ^ 0x736F6D6570736575, v1 = key[1] ^ 0x646F72616E646F6D;
    uint64_t v2 = key[0] ^ 0x6C7967656E657261, v3 = key[1] ^ 0x7465646279746573;
    const uint64_t words[] = { a, b, 16ull << 56, 0, 0 };
    for (int i = 0; i < 5; i++) {
        if (i < 3) v3 ^= words[i];
        if (i == 3) v2 ^= 0xFF;
        for (int round = 0; round < 2; round++) {
            v0 += v1;  v1 = rotate(v1, 13);  v1 ^= v0;  v0 = rotate(v0, 32);
            v2 += v3;  v3 = rotate(v3, 16);  v3 ^= v2;
            v0 += v3;  v3 = rotate(v3, 21);  v3 ^= v0;
            v2 += v1;  v1 = rotate(v1, 17);  v1 ^= v2;  v2 = rotate(v2, 32);
        }
        if (i < 3) v0 ^= words[i];
    }
    return v0 ^ v1 ^ v2 ^ v3;
}

// Until the first TCP connection good enough for numbers that must not always be
// the same, afterwards nobody can guess them
uint32_t lwip_random(void)
{
    static uint64_t state;
    if (key[0]) return siphash(++state, micros());
    state = ((uint32_t)state ^ (uint32_t)micros()) * 1664525 + 1013904223;
    return (uint32_t)state ^ (uint32_t)state >> 15;
}

// First sequence number of a TCP connection as in RFC 6528: a clock with steps of
// 4 microseconds plus something secret that depends on both sides. If others could
// guess it they could send data in the name of someone else
uint32_t lwip_first_number(const void *our_ip, uint16_t our_port,
                           const void *ip, uint16_t port)
{
    // The generator needs a moment after the start, so do not ask it earlier
    if (!key[0]) {
        if (rng_read(key, sizeof key) != 0) {
            key[0] = (uint64_t)lwip_random() << 32 | lwip_random();
            key[1] = (uint64_t)lwip_random() << 32 | lwip_random();
        }
        key[0] |= 1;
    }
    uint32_t from, to;
    memcpy(&from, our_ip, 4);
    memcpy(&to, ip, 4);
    return (uint32_t)(micros() / 4)
           + (uint32_t)siphash((uint64_t)from << 32 | to,
                               (uint64_t)our_port << 16 | port);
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
