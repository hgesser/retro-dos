// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ids.c: names for the numbers of PCI and USB devices
//
// This is what both files look like, indented with tabs:
//     1106  VIA Technologies, Inc.
//         3483  VL805/806 xHCI USB 3.0 Controller
//     C 0c  Serial bus controller          (classes, after the vendors)
//         03  USB controller
// Vendors and classes are sorted. So it is enough to look at the middle of what
// is left again and again instead of reading the whole file. The Makefile drops
// comments and lines with two tabs

#include "cp437.h"
#include "ids.h"
#include "path.h"

static struct database {
    const char          *path;
    int                  state;     // 0 = not opened yet, -1 = missing
    const struct volume *volume;
    struct fat_cursor    file;
    uint32_t             block;     // this part of the file is in data
    uint8_t              data[512];
} databases[] = {
    { .path = "a:\\dos\\pci.ids" },
    { .path = "a:\\dos\\usb.ids" },
};

static int open(struct database *b)
{
    struct location  l;
    struct fat_entry f;
    if (b->state == 0) {
        b->state = -1;
        if (path_find(b->path, &l, &f) == 0 && !(f.attr & ATTR_DIR)) {
            b->volume = l.volume;
            b->block  = 0xFFFFFFFF;
            fat_open(&b->file, &f);
            b->state  = 1;
        }
    }
    return b->state > 0;
}

// Character at position pos, -1 = end of file
static int char_at(struct database *b, uint32_t pos)
{
    if (pos >= b->file.size) return -1;
    if (pos / 512 != b->block) {
        b->block = 0xFFFFFFFF;
        if (fat_read_at(b->volume, &b->file, pos / 512 * 512, b->data, 512)
            <= 0)
            return -1;
        b->block = pos / 512;
    }
    return b->data[pos % 512];
}

static uint32_t next_line(struct database *b, uint32_t pos)
{
    int c;
    while ((c = char_at(b, pos)) >= 0) {
        pos++;
        if (c == '\n') break;
    }
    return pos;
}

// Hexadecimal number of fixed length followed by two spaces, -1 = none
static int number_at(struct database *b, uint32_t pos, int digits)
{
    int v = 0;
    for (int i = 0; i < digits; i++) {
        int c = char_at(b, pos++);
        if (c >= '0' && c <= '9')      v = v << 4 | (c - '0');
        else if (c >= 'a' && c <= 'f') v = v << 4 | (c - 'a' + 10);
        else return -1;
    }
    return char_at(b, pos) == ' ' && char_at(b, pos + 1) == ' ' ? v : -1;
}

#define KEY_CLASS 0x10000           // classes come after all vendors
#define KEY_OTHER 0x20000           // followed by lists we do not use

// What the line is sorted by, -1 = indented, empty or a comment
static int key_at(struct database *b, uint32_t pos)
{
    int c = char_at(b, pos);
    if (c == '\t' || c == '\n' || c == '#') return -1;
    int v = number_at(b, pos, 4);
    if (v >= 0) return v;
    if (c == 'C' && char_at(b, pos + 1) == ' ') {
        v = number_at(b, pos + 2, 2);
        if (v >= 0) return KEY_CLASS | v;
    }
    return KEY_OTHER;
}

// Find the start of the line with this key, 1 = found
static int find(struct database *b, int key, uint32_t *line)
{
    uint32_t low = 0, high = b->file.size;
    while (high - low > 1024) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t pos = next_line(b, middle);
        int k = -1;
        while (pos < high && (k = key_at(b, pos)) < 0)
            pos = next_line(b, pos);
        if (pos < high && k <= key) low = pos;
        else                        high = middle;
    }

    // The rest one after the other
    for (uint32_t pos = low; pos < b->file.size; pos = next_line(b, pos)) {
        int k = key_at(b, pos);
        if (k == key) {
            *line = pos;
            return 1;
        }
        if (k > key) break;
    }
    return 0;
}

// The same one level deeper, below the line *line
static int find_below(struct database *b, int number, int digits,
                      uint32_t *line)
{
    for (uint32_t pos = next_line(b, *line); pos < b->file.size;
         pos = next_line(b, pos)) {
        if (key_at(b, pos) >= 0) break;             // the next vendor
        if (char_at(b, pos) == '\t'
            && number_at(b, pos + 1, digits) == number) {
            *line = pos + 1;
            return 1;
        }
    }
    return 0;
}

// Name from pos to the end of the line, converted from UTF-8 to CP437
static void copy_name(struct database *b, uint32_t pos, char *name)
{
    int n = 0, c;
    while (n < IDS_NAME - 1 && (c = char_at(b, pos++)) >= ' ') {
        uint32_t u = c;
        int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        if (more) u = c & (0x3F >> more);
        for (; more > 0 && (char_at(b, pos) & 0xC0) == 0x80; more--)
            u = u << 6 | (char_at(b, pos++) & 0x3F);
        uint8_t out = cp437_from_unicode(u);
        name[n++] = out ? out : '?';
    }
    name[n] = 0;
}

void ids_device(int database, uint32_t vendor, uint32_t device,
                char *vendor_name, char *device_name)
{
    struct database *b = &databases[database];
    uint32_t line;
    vendor_name[0] = device_name[0] = 0;
    if (!open(b) || !find(b, vendor, &line)) return;
    copy_name(b, line + 6, vendor_name);
    if (find_below(b, device, 4, &line)) copy_name(b, line + 6, device_name);
}

void ids_class(int database, uint32_t class, uint32_t subclass, char *name)
{
    struct database *b = &databases[database];
    uint32_t line;
    name[0] = 0;
    if (!open(b) || !find(b, KEY_CLASS | class, &line)) return;
    copy_name(b, line + 6, name);
    if (find_below(b, subclass, 2, &line)) copy_name(b, line + 4, name);
}
