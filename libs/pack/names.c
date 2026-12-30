// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// names.c: file names and times for archive programs

#include <ctype.h>
#include <dir.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "cp437.h"
#include "names.h"

static int is_separator(char c)
{
    return c == '\\' || c == '/';
}

const char *name_last(const char *path)
{
    const char *last = path;
    for (; *path; path++)
        if (is_separator(*path) || *path == ':') last = path + 1;
    return last;
}

// ---- Finding files ----

static int add(struct names *n, const char *path, int skip,
               const struct ffblk *f)
{
    if (n->count == n->room) {
        int room = n->room ? n->room * 2 : 64;
        struct found *list = realloc(n->list, room * sizeof *list);
        if (!list) return -1;
        n->list = list;
        n->room = room;
    }
    struct found *e = &n->list[n->count];
    e->path = malloc(strlen(path) + 1);
    if (!e->path) return -1;
    strcpy(e->path, path);
    e->skip = skip;
    e->attr = f->ff_attrib;
    e->date = f->ff_fdate;
    e->time = f->ff_ftime;
    e->size = f->ff_fsize;
    n->count++;
    return 0;
}

static int search(struct names *n, const char *pattern, int skip, int recurse)
{
    char path[2 * PATH_SIZE];
    struct ffblk f;
    int before = n->count, length = name_last(pattern) - pattern;

    for (int r = findfirst(pattern, &f, FA_DIREC | FA_HIDDEN | FA_SYSTEM);
         r == 0; r = findnext(&f)) {
        if (f.ff_attrib & 0x08) continue;               // volume label
        if (strcmp(f.ff_name, ".") == 0 || strcmp(f.ff_name, "..") == 0)
            continue;
        int is_dir = f.ff_attrib & FA_DIREC;
        if (is_dir && !recurse) continue;
        if (snprintf(path, PATH_SIZE + 4, "%.*s%s", length, pattern, f.ff_name)
            >= PATH_SIZE - 4)
            continue;
        if (add(n, path, skip, &f) != 0) return -1;
        if (is_dir) {
            strcat(path, "\\*");
            if (search(n, path, skip, 1) < 0) return -1;
        }
    }
    return n->count - before;
}

int names_find(struct names *n, const char *base, const char *pattern,
               int recurse)
{
    char path[2 * PATH_SIZE];
    int skip = 0, length = strlen(base);
    if (strlen(pattern) + length + 4 > PATH_SIZE) return 0;

    // A path with a drive or from the root directory does not need base
    path[0] = 0;
    if (length && !is_separator(pattern[0]) && pattern[1] != ':') {
        strcpy(path, base);
        if (!is_separator(path[length - 1]) && path[length - 1] != ':')
            strcat(path, "\\");
        skip = strlen(path);
    }
    strcat(path, pattern);

    // "games\\" means the directory, "." and "c:" its whole content
    length = strlen(path);
    while (length > skip + 1 && is_separator(path[length - 1])
           && path[length - 2] != ':')
        path[--length] = 0;
    const char *last = name_last(path);
    if (*last == 0)
        strcat(path, "*");
    else if (strcmp(last, ".") == 0 || strcmp(last, "..") == 0)
        strcat(path, "\\*");
    return search(n, path, skip, recurse);
}

int name_same_file(const char *a, const char *b)
{
    char x[PATH_SIZE], y[PATH_SIZE];
    return bdos_call2(0x60, (uint64_t)a, (uint64_t)x) == 0
           && bdos_call2(0x60, (uint64_t)b, (uint64_t)y) == 0
           && stricmp(x, y) == 0;
}

// ---- Converting names ----

static char *put_utf8(char *d, uint32_t u)
{
    if (u < 0x80) {
        *d++ = u;
    } else if (u < 0x800) {
        *d++ = 0xC0 | u >> 6;
        *d++ = 0x80 | (u & 0x3F);
    } else {
        *d++ = 0xE0 | u >> 12;
        *d++ = 0x80 | (u >> 6 & 0x3F);
        *d++ = 0x80 | (u & 0x3F);
    }
    return d;
}

void name_to_archive(char *dst, const char *path)
{
    // Drive, leading \ and parts such as ..\ have no place in an archive
    if (path[0] && path[1] == ':') path += 2;
    for (;;) {
        int n = path[0] == '.' ? path[1] == '.' ? 2 : 1 : 0;
        if (!is_separator(path[n])) break;
        path += n + 1;
    }
    char *end = dst + ARCHIVE_NAME - 4;
    for (; *path && dst < end; path++)
        dst = put_utf8(dst, is_separator(*path) ? '/'
                                                : cp437_to_unicode(*path));
    *dst = 0;
}

// Next character, 0xFFFFFFFF = not valid UTF-8
static uint32_t get_utf8(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t u = *p++;
    int more = u < 0x80 ? 0 : u >= 0xF0 ? 3 : u >= 0xE0 ? 2 : u >= 0xC2 ? 1 : -1;
    if (more < 0) return 0xFFFFFFFF;
    if (more) u &= 0x3F >> more;
    while (more-- > 0) {
        if ((*p & 0xC0) != 0x80) return 0xFFFFFFFF;
        u = u << 6 | (*p++ & 0x3F);
    }
    *s = (const char *)p;
    return u;
}

static int is_utf8(const char *s)
{
    while (*s)
        if (get_utf8(&s) == 0xFFFFFFFF) return 0;
    return 1;
}

// macOS splits umlauts into letter and dots, put them together again
static char combine(char c)
{
    static const char plain[] = "aouAOU", umlaut[] = "äöüÄÖÜ";
    const char *p = c ? strchr(plain, c) : 0;
    return p ? umlaut[p - plain] : c;
}

int name_from_archive(char *dst, int size, const char *name, int utf8)
{
    int n = 0, start = 0;               // start = start of the current part
    if (utf8 < 0) utf8 = is_utf8(name);

    for (;;) {
        uint32_t u = (uint8_t)*name;
        char c;
        if (utf8 && u) {
            u = get_utf8(&name);
            if (u == 0xFFFFFFFF) {
                u = '_';
                name++;
            }
            if (u >= 0x300 && u < 0x370) {          // accents
                if (u == 0x308 && n > start) dst[n - 1] = combine(dst[n - 1]);
                continue;
            }
            c = cp437_from_unicode(u);
        } else {
            c = u;
            if (u) name++;
        }
        if (u != 0 && u != '/') {
            if (c == 0 || (uint8_t)c < ' ' || strchr("\\:*?\"<>|", c)) c = '_';
            if (n >= size - 3) return -1;
            dst[n++] = c;
            continue;
        }

        // A part is complete
        dst[n] = 0;
        const char *part = &dst[start];
        if (strcmp(part, "..") == 0) return -1;
        if (strcmp(part, ".") == 0) n = start;
        while (n > start && (dst[n - 1] == '.' || dst[n - 1] == ' ')) n--;
        dst[n] = 0;
        // These names belong to devices
        if (stricmp(part, "con") == 0 || stricmp(part, "nul") == 0) {
            memmove(&dst[start + 1], &dst[start], n - start + 1);
            dst[start] = '_';
            n++;
        }
        if (u == 0) break;
        if (n > start) dst[n++] = '\\';           // // also counts as just one
        start = n;
    }
    if (n > 0 && dst[n - 1] == '\\') n--;
    dst[n] = 0;
    return n > 0 ? 0 : -1;
}

static int same(char a, char b)
{
    if (is_separator(a) && is_separator(b)) return 1;
    return tolower((uint8_t)a) == tolower((uint8_t)b);
}

int name_matches(const char *pattern, const char *name)
{
    for (; *pattern; pattern++, name++) {
        if (*pattern == '*') {
            while (*pattern == '*') pattern++;
            if (*pattern == 0) return 1;
            for (; *name; name++)
                if (name_matches(pattern, name)) return 1;
            return 0;
        }
        if (is_separator(*pattern) && !pattern[1] && !*name) return 1;
        if (!*name || (*pattern != '?' && !same(*pattern, *name))) return 0;
    }
    return *name == 0 || is_separator(*name) || is_separator(name[-1]);
}

void make_parents(const char *path)
{
    char part[PATH_SIZE];
    for (int i = 0; path[i] && i < PATH_SIZE - 1; i++) {
        if (i > 0 && is_separator(path[i]) && path[i - 1] != ':') {
            part[i] = 0;
            mkdir(part);                // usually exists already
        }
        part[i] = path[i];
    }
}

// ---- Times ----

time_t time_from_fat(uint16_t date, uint16_t time)
{
    struct tm t = {
        .tm_year = (date >> 9) + 80, .tm_mon = (date >> 5 & 15) - 1,
        .tm_mday = date & 31,        .tm_hour = time >> 11,
        .tm_min  = time >> 5 & 63,   .tm_sec = (time & 31) * 2,
    };
    return mktime(&t);
}

void time_to_fat(time_t seconds, uint16_t *date, uint16_t *time)
{
    const struct tm *t = gmtime(&seconds);
    if (seconds < 0 || !t || t->tm_year < 80 || t->tm_year > 199) {
        *date = 1 << 5 | 1;             // 1980-01-01
        *time = 0;
        return;
    }
    *date = (t->tm_year - 80) << 9 | (t->tm_mon + 1) << 5 | t->tm_mday;
    *time = t->tm_hour << 11 | t->tm_min << 5 | t->tm_sec / 2;
}
