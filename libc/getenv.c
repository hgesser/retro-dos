// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// getenv.c: read environment variables. In a file of its own, so that programs
// with a dos_main() can use it, too

#include <nls.h>
#include <stdlib.h>
#include <string.h>

char *getenv(const char *name)
{
    size_t n = strlen(name);
    for (const char *s = __environment; s && *s; s += strlen(s) + 1)
        if (strnicmp(s, name, n) == 0 && s[n] == '=')
            return (char *)&s[n + 1];
    return 0;
}
