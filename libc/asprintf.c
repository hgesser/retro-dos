// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// asprintf.c: write text to new memory

#include <stdio.h>
#include <stdlib.h>

int vasprintf(char **result, const char *format, va_list args)
{
    va_list again;
    va_copy(again, args);
    int n = vsnprintf(0, 0, format, args);
    *result = n < 0 ? 0 : malloc(n + 1);
    if (*result) vsnprintf(*result, n + 1, format, again);
    va_end(again);
    return *result ? n : -1;
}

int asprintf(char **result, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vasprintf(result, format, args);
    va_end(args);
    return n;
}
