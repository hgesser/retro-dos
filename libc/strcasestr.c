// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// strcasestr.c: in a file of its own like strlcpy.c

#include <string.h>

char *strcasestr(const char *s, const char *what)
{
    size_t n = strlen(what);
    for (;; s++) {
        if (strnicmp(s, what, n) == 0) return (char *)s;
        if (*s == 0) return 0;
    }
}
