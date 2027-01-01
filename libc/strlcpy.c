// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// strlcpy.c: copy strings without writing too much. In a file of its own, because some
// ported programs have their own functions

#include <string.h>

size_t strlcpy(char *dst, const char *src, size_t size)
{
    size_t length = strlen(src);
    if (size > 0) {
        size_t n = length < size ? length : size - 1;
        memcpy(dst, src, n);
        dst[n] = 0;
    }
    return length;
}

size_t strlcat(char *dst, const char *src, size_t size)
{
    size_t n = strnlen(dst, size);
    return n + strlcpy(dst + n, src, size - n);
}
