// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// gettext.c: messages in other languages
//
// msgfmt turns po/de.po into de.mo. After a header this file has two tables
// with length and position of every text: first the English ones, sorted, then
// the translations. We load it completely, on the first message. This uses only
// the BDOS and not malloc, because COMMAND.COM needs it, too

#include <libintl.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "cp437.h"

#define MO_MAGIC   0x950412DE
#define MAX_SIZE   0x100000         // larger is certainly not one of ours
#define LANG_SIZE  9

struct header {
    uint32_t magic, version, count;
    uint32_t originals, translations;       // positions of the tables
};

struct entry {
    uint32_t length, offset;
};

static char  language[LANG_SIZE];   // the one we last looked for
static char *data = 0;              // its file, 0 = none, so English

// "de_DE.UTF-8" -> "de"
static void wanted(char *dst)
{
    const char *s = getenv("LANG");
    int n = 0;
    for (; s && n < LANG_SIZE - 1; s++) {
        char c = *s | 0x20;
        if (c < 'a' || c > 'z') break;
        dst[n++] = c;
    }
    dst[n] = 0;
}

// The files are in UTF-8, the screen uses CP437. This never gets longer
static void convert(char *s)
{
    const uint8_t *src = (const uint8_t *)s;
    while (*src) {
        uint32_t c = *src++;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) c &= 0x3F >> more;
        while (more-- > 0 && (*src & 0xC0) == 0x80)
            c = c << 6 | (*src++ & 0x3F);
        if (c >= 0x80) {
            c = cp437_from_unicode(c);
            if (c == 0) c = '?';
        }
        *s++ = (char)c;
    }
    *s = 0;
}

static const struct entry *table(uint32_t offset)
{
    return (const struct entry *)(data + offset);
}

// Is everything within the file, and does every text have its final 0?
static int valid(uint32_t size)
{
    const struct header *h = (const struct header *)data;
    if (size < sizeof *h || h->magic != MO_MAGIC || h->version >> 16 != 0
        || h->count > size / sizeof(struct entry)) return 0;

    uint32_t tables[] = { h->originals, h->translations };
    for (int t = 0; t < 2; t++) {
        if (tables[t] % 4 != 0 || tables[t] > size
            || h->count * sizeof(struct entry) > size - tables[t]) return 0;
        const struct entry *e = table(tables[t]);
        for (uint32_t i = 0; i < h->count; i++)
            if (e[i].offset >= size || e[i].length >= size - e[i].offset
                || data[e[i].offset + e[i].length] != 0) return 0;
    }
    return 1;
}

static void load(void)
{
    char path[7 + LANG_SIZE + 3] = "a:\\dos\\";
    strcat(strcat(path, language), ".mo");

    if (data) bdos_call(0x49, (uint64_t)data);
    data = 0;
    if (!language[0]) return;
    int64_t handle = bdos_call2(0x3D, (uint64_t)path, OPEN_READ);
    if (handle < 0) return;

    int64_t size = bdos_call3(0x42, handle, 0, SEEK_FROM_END), used = 0, n;
    bdos_call3(0x42, handle, 0, SEEK_FROM_START);
    if (size > 0 && size <= MAX_SIZE)
        data = (char *)bdos_call(0x48, size);
    while (data && used < size
           && (n = bdos_call3(0x3F, handle, (uint64_t)data + used,
                              size - used)) > 0)
        used += n;
    bdos_call(0x3E, handle);
    if (!data) return;
    if (used < size || !valid(size)) {
        bdos_call(0x49, (uint64_t)data);
        data = 0;
        return;
    }
    const struct header *h = (const struct header *)data;
    for (uint32_t i = 0; i < h->count; i++)
        convert(data + table(h->translations)[i].offset);
}

char *gettext(const char *text)
{
    char now[LANG_SIZE];
    wanted(now);
    if (strcmp(now, language) != 0) {   // set LANG=... works at once
        strcpy(language, now);
        load();
    }
    if (!data || !*text) return (char *)text;

    const struct header *h = (const struct header *)data;
    uint32_t low = 0, high = h->count;
    while (low < high) {
        uint32_t middle = (low + high) / 2;
        int order = strcmp(text, data + table(h->originals)[middle].offset);
        if (order == 0) {
            char *found = data + table(h->translations)[middle].offset;
            return *found ? found : (char *)text;
        }
        if (order < 0) high = middle;
        else           low = middle + 1;
    }
    return (char *)text;
}
