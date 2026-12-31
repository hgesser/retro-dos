// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// names.c: names of files that come from another computer, see names.h

#include <bdos.h>
#include <ctype.h>
#include <dir.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "keys.h"
#include "names.h"
#include "terminal.h"

// ---- Letters with accents ----

// In UTF-8 a mark is CC and the second byte here, the letter with it C3 and the third one.
// Capital letters have 0x20 less there, too
static const struct { char letter; uint8_t mark, both; } marks[] = {
    { 'a', 0x80, 0xA0 }, { 'e', 0x80, 0xA8 }, { 'i', 0x80, 0xAC }, { 'o', 0x80, 0xB2 },
    { 'u', 0x80, 0xB9 }, { 'a', 0x81, 0xA1 }, { 'e', 0x81, 0xA9 }, { 'i', 0x81, 0xAD },
    { 'o', 0x81, 0xB3 }, { 'u', 0x81, 0xBA }, { 'y', 0x81, 0xBD }, { 'a', 0x82, 0xA2 },
    { 'e', 0x82, 0xAA }, { 'i', 0x82, 0xAE }, { 'o', 0x82, 0xB4 }, { 'u', 0x82, 0xBB },
    { 'a', 0x83, 0xA3 }, { 'n', 0x83, 0xB1 }, { 'o', 0x83, 0xB5 }, { 'a', 0x88, 0xA4 },
    { 'e', 0x88, 0xAB }, { 'i', 0x88, 0xAF }, { 'o', 0x88, 0xB6 }, { 'u', 0x88, 0xBC },
    { 'y', 0x88, 0xBF }, { 'a', 0x8A, 0xA5 }, { 'c', 0xA7, 0xA7 },
};

size_t name_compose(char *to, const char *from)
{
    char *start = to;
    while (*from) {
        uint8_t both = 0;
        if (isalpha((uint8_t)*from) && (uint8_t)from[1] == 0xCC)
            for (size_t i = 0; i < sizeof marks / sizeof *marks; i++)
                if (marks[i].letter == tolower(*from) && marks[i].mark == (uint8_t)from[2])
                    both = marks[i].both;
        if (both == 0xBF && *from == 'Y') both = 0;     // is somewhere else
        if (!both) {
            *to++ = *from++;
            continue;
        }
        if (isupper((uint8_t)*from)) both -= 0x20;
        *to++ = (char)0xC3;
        *to++ = both;
        from += 3;
    }
    *to = 0;
    return to - start;
}

// ---- Paths ----

static int start(char *dos)
{
    const char *home = getenv("HOME");
    if (home && home[0] != '~' && bdos_call2(0x60, (uint64_t)home, (uint64_t)dos) == 0)
        return 1;
    return getcwd(dos, PATH_SIZE) != 0;
}

// One part of a path. Characters that have a meaning in DOS must not get into it, above
// all the backslash
static int add_part(char *dos, const char *part, size_t size, int pattern)
{
    size_t n = strlen(dos), first;
    uint32_t state = 0;
    if (n && dos[n - 1] != '\\') {
        if (n + 1 >= PATH_SIZE) return 0;
        dos[n++] = '\\';
    }
    first = n;
    for (size_t i = 0; i < size; i++) {
        char c;
        if (terminal_convert(&c, part + i, 1, &state) == 0) continue;
        if (n + 1 >= PATH_SIZE) return 0;
        if ((uint8_t)c < ' ' || strchr("\\/:\"<>|", c) || (!pattern && strchr("*?", c)))
            c = '_';
        dos[n++] = c;
    }
    // DOS would leave out dots and spaces at the end, ".. " must not become ".."
    if (n > first && strchr(". ", dos[n - 1])) dos[n - 1] = '_';
    dos[n] = 0;
    return n > first;
}

int name_to_dos(char *dos, const char *name, int how)
{
    char utf8[NAME_SIZE], *s = utf8;
    int where = NAME_OK;
    if (strlen(name) >= sizeof utf8) return NAME_BAD;
    name_compose(utf8, name);

    // Somebody could type d:\dir. In all other names a backslash is a normal character,
    // it could be a trap
    if (isalpha((uint8_t)s[0]) && s[1] == ':')
        for (char *p = s + 2; *p && *p != '/'; p++)
            if (*p == '\\') *p = '/';

    if (*s == '/' || (isalpha((uint8_t)s[0]) && s[1] == ':')) where = NAME_ROOT;
    else if (!start(dos)) return NAME_BAD;
    if (*s == '~' && (!s[1] || s[1] == '/')) s++;

    while (*s) {
        size_t size = strcspn(s, "/");
        const char *part = s;
        s += size;
        while (*s == '/') s++;
        if (size == 0 || (size == 1 && *part == '.')) continue;
        if (size == 2 && part[0] == '.' && part[1] == '.') {
            if (where == NAME_ROOT) continue;
            char *end = strrchr(dos, '\\');
            if (!end[1]) where = NAME_ROOT;             // d:\ already
            else end[end == dos + 2] = 0;
        } else if (where == NAME_ROOT || ((how & NAME_DRIVE) && size == 2 && part[1] == ':'
                                          && isalpha((uint8_t)*part))) {
            if (size != 2 || !isalpha((uint8_t)*part) || part[1] != ':') return NAME_BAD;
            dos[0] = tolower(*part);
            strcpy(dos + 1, ":\\");
            where = NAME_OK;
        } else if (!add_part(dos, part, size, (how & NAME_PATTERN) && !*s)) {
            return NAME_BAD;
        }
    }
    return where;
}

void name_utf8(char *to, size_t size, const char *text)
{
    size_t n = 0;
    for (; *text && n + 3 < size; text++) n += keys_utf8(to + n, *text);
    to[n] = 0;
}

void name_from_dos(char *name, const char *dos)
{
    name[0] = '/';
    name_utf8(name + 1, NAME_SIZE - 1, dos);
    for (char *s = name; *s; s++)
        if (*s == '\\') *s = '/';
    name[1] = tolower(name[1]);
    size_t n = strlen(name);
    if (n > 3 && name[n - 1] == '/') name[n - 1] = 0;
}
