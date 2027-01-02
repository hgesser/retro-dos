// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// iconv.c: convert between character sets. NetSurf needs this for forms and for saving
// text. When it reads pages, libparserutils converts them itself and knows more of them

#include <errno.h>
#include <iconv.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "cp437.h"

enum { UTF8, ASCII, LATIN1, WINDOWS, DOS };

struct iconv { int from, to; };

static const struct { const char *name; int set; } names[] = {
    { "UTF-8", UTF8 },         { "UTF8", UTF8 },          { "US-ASCII", ASCII },
    { "ASCII", ASCII },        { "ISO-8859-1", LATIN1 },  { "LATIN1", LATIN1 },
    { "Windows-1252", WINDOWS }, { "CP1252", WINDOWS },   { "CP437", DOS },
    { "IBM437", DOS },
};

// 80h to 9Fh in Windows-1252, 0 = unused
static const uint16_t windows[32] = {
    0x20AC, 0, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0, 0x017D, 0,
    0, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0, 0x017E, 0x0178,
};

static int find(const char *name)
{
    size_t n = strcspn(name, "/");          // "//TRANSLIT" and the like
    for (size_t i = 0; i < sizeof names / sizeof *names; i++)
        if (strlen(names[i].name) == n && strnicmp(names[i].name, name, n) == 0)
            return names[i].set;
    return -1;
}

iconv_t iconv_open(const char *to, const char *from)
{
    struct iconv set = { find(from), find(to) };
    iconv_t cd = set.from < 0 || set.to < 0 ? 0 : malloc(sizeof *cd);
    if (!cd) {
        errno = EINVAL;
        return (iconv_t)-1;
    }
    *cd = set;
    return cd;
}

int iconv_close(iconv_t cd)
{
    free(cd);
    return 0;
}

// Read a character, returns its length. 0 = the rest is missing, -1 = invalid
static int get(int set, const uint8_t *s, size_t n, uint32_t *u)
{
    *u = s[0];
    if (set == LATIN1 || s[0] < 0x80) return 1;
    if (set == DOS) {
        *u = cp437_to_unicode(s[0]);
        return 1;
    }
    if (set == WINDOWS) {
        if (s[0] < 0xA0) *u = windows[s[0] - 0x80];
        return *u ? 1 : -1;
    }
    if (set == ASCII || s[0] < 0xC2 || s[0] > 0xF4) return -1;
    int length = s[0] < 0xE0 ? 2 : s[0] < 0xF0 ? 3 : 4;
    *u = s[0] & (0x7F >> length);
    for (int i = 1; i < length; i++) {
        if ((size_t)i >= n) return 0;
        if ((s[i] & 0xC0) != 0x80) return -1;
        *u = *u << 6 | (s[i] & 0x3F);
    }
    if ((length == 3 && *u < 0x800) || (length == 4 && *u < 0x10000) || *u > 0x10FFFF
        || (*u >= 0xD800 && *u < 0xE000)) return -1;
    return length;
}

// Write a character, returns its length. 0 = does not exist in this set
static int put(int set, uint32_t u, uint8_t *s)
{
    s[0] = u;
    if (u < 0x80) return 1;
    switch (set) {
        case ASCII:  return 0;
        case LATIN1: return u < 0x100;
        case DOS:
            if (u == 0x1E9E) u = 0xDF;      // the new capital sharp s, as it was before
            return (s[0] = cp437_from_unicode(u)) != 0;
        case WINDOWS:
            for (int i = 0; i < 32; i++)
                if (windows[i] == u) {
                    s[0] = 0x80 + i;
                    return 1;
                }
            return u >= 0xA0 && u < 0x100;
    }
    int length = u < 0x800 ? 2 : u < 0x10000 ? 3 : 4;
    for (int i = length - 1; i > 0; i--, u >>= 6) s[i] = 0x80 | (u & 0x3F);
    s[0] = (0xF00 >> length & 0xFF) | u;
    return length;
}

size_t iconv(iconv_t cd, char **in, size_t *in_left, char **out, size_t *out_left)
{
    if (!in || !*in) return 0;
    while (*in_left > 0) {
        uint32_t u;
        uint8_t s[4];
        int from = get(cd->from, (const uint8_t *)*in, *in_left, &u);
        int to = from > 0 ? put(cd->to, u, s) : 0;
        if (from <= 0 || to == 0) {
            errno = from == 0 ? EINVAL : EILSEQ;
            return (size_t)-1;
        }
        if ((size_t)to > *out_left) {
            errno = E2BIG;
            return (size_t)-1;
        }
        memcpy(*out, s, to);
        *in += from;   *in_left -= from;
        *out += to;    *out_left -= to;
    }
    return 0;
}
