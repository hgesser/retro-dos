// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// strdup.c: copy strings to new memory. Not in string.c, because malloc brings
// along start.c, which programs with a dos_main() cannot use

#include <stdlib.h>
#include <string.h>

char *strdup(const char *s)
{
    size_t n = strlen(s) + 1;
    char *copy = malloc(n);
    return copy ? memcpy(copy, s, n) : 0;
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
