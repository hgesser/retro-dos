// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// screentext.c: put text into the array of screen.h. What does not fit is cut off

#include <stdint.h>
#include "screen.h"
#ifndef __RETRODOS__
#include "cp437.h"

// Other systems use UTF-8, the array always has characters of CP437
static uint8_t next(const char **s)
{
    uint32_t c = (uint8_t)*(*s)++;
    int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
    if (more) c &= 0x3F >> more;
    while (more-- > 0 && (**s & 0xC0) == 0x80) c = c << 6 | (*(*s)++ & 0x3F);
    uint8_t known = cp437_from_unicode(c);
    return known ? known : '?';
}
#else
static uint8_t next(const char **s) { return *(*s)++; }
#endif

void screen_text(int x, int y, int color, const char *s)
{
    if (y < 0 || y >= SCREEN_HEIGHT) return;
    for (; *s && x < SCREEN_WIDTH; x++) {
        uint8_t c = next(&s);
        if (x >= 0) screen[y][x] = color << 8 | c;
    }
}
