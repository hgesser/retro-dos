// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// zip.c: read and write the structure of ZIP files

#include <libintl.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "zip.h"

static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

static uint8_t *put16(uint8_t *p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
    return p + 2;
}

static uint8_t *put32(uint8_t *p, uint32_t v)
{
    return put16(put16(p, v), v >> 16);
}

const char *zip_error(int error)
{
    switch (error) {
        case ZIP_BIG:    return _("ZIP64 is not supported");
        case ZIP_MEMORY: return _("not enough memory");
        default:         return _("not a ZIP archive, or damaged");
    }
}

static int read_at(int handle, int64_t pos, void *data, int64_t n)
{
    if ((int64_t)bdos_call3(0x42, handle, pos, SEEK_FROM_START) < 0) return -1;
    return (int64_t)bdos_call3(0x3F, handle, (uint64_t)data, n) == n ? 0 : -1;
}

struct zip_entry *zip_add(struct zip *z)
{
    if (z->count == z->room) {
        int room = z->room ? z->room * 2 : 64;
        struct zip_entry *list = realloc(z->list, room * sizeof *list);
        if (!list) return 0;
        z->list = list;
        z->room = room;
    }
    struct zip_entry *e = &z->list[z->count++];
    memset(e, 0, sizeof *e);
    return e;
}

// Find the end: a comment may follow it
static int find_end(int handle, int64_t size, uint8_t *end)
{
    int64_t n = size < 65535 + ZIP_END_SIZE ? size : 65535 + ZIP_END_SIZE;
    uint8_t *tail = malloc(n + 1);
    if (!tail) return ZIP_MEMORY;
    int found = ZIP_BAD;
    if (read_at(handle, size - n, tail, n) == 0)
        for (int64_t i = n - ZIP_END_SIZE; i >= 0 && found; i--)
            if (get32(&tail[i]) == ZIP_END
                && i + ZIP_END_SIZE + get16(&tail[i + 20]) <= n) {
                memcpy(end, &tail[i], ZIP_END_SIZE);
                found = 0;
            }
    free(tail);
    return found;
}

int zip_read(int handle, struct zip *z)
{
    uint8_t end[ZIP_END_SIZE];
    int64_t size = bdos_call3(0x42, handle, 0, SEEK_FROM_END);
    if (size < ZIP_END_SIZE) return ZIP_BAD;
    int r = find_end(handle, size, end);
    if (r) return r;

    uint32_t count = get16(end + 10), bytes = get32(end + 12);
    uint32_t start = get32(end + 16);
    if (count == 0xFFFF || bytes == 0xFFFFFFFF || start == 0xFFFFFFFF)
        return ZIP_BIG;
    if ((int64_t)start + bytes > size) return ZIP_BAD;

    uint8_t *all = malloc(bytes + 1), *p = all;
    if (!all) return ZIP_MEMORY;
    if (bytes && read_at(handle, start, all, bytes) != 0) r = ZIP_BAD;
    for (; count > 0 && !r; count--) {
        const uint8_t *limit = all + bytes;
        if (limit - p < ZIP_CENTRAL_SIZE || get32(p) != ZIP_CENTRAL) {
            r = ZIP_BAD;
            break;
        }
        uint32_t name = get16(p + 28), extra = get16(p + 30);
        uint32_t comment = get16(p + 32);
        if (limit - p < (int64_t)(ZIP_CENTRAL_SIZE + name + extra + comment)) {
            r = ZIP_BAD;
            break;
        }
        struct zip_entry *e = zip_add(z);
        if (e) {
            e->name  = malloc(name + 1);
            e->extra = malloc(extra + comment + 1);
        }
        if (!e || !e->name || !e->extra) {
            r = ZIP_MEMORY;
            break;
        }
        e->made_by = get16(p + 4);
        e->needs   = get16(p + 6);
        e->flags   = get16(p + 8);
        e->method  = get16(p + 10);
        e->time    = get16(p + 12);
        e->date    = get16(p + 14);
        e->crc     = get32(p + 16);
        e->packed  = get32(p + 20);
        e->size    = get32(p + 24);
        e->attr    = get32(p + 38);
        e->offset  = get32(p + 42);
        e->extra_size   = extra;
        e->comment_size = comment;
        memcpy(e->name, p + ZIP_CENTRAL_SIZE, name);
        e->name[name] = 0;
        memcpy(e->extra, p + ZIP_CENTRAL_SIZE + name, extra + comment);
        if (e->packed == 0xFFFFFFFF || e->size == 0xFFFFFFFF
            || e->offset == 0xFFFFFFFF)
            r = ZIP_BIG;
        p += ZIP_CENTRAL_SIZE + name + extra + comment;
    }
    free(all);
    return r;
}

int64_t zip_data(int handle, const struct zip_entry *e)
{
    uint8_t head[ZIP_LOCAL_SIZE];
    if (read_at(handle, e->offset, head, sizeof head) != 0
        || get32(head) != ZIP_LOCAL)
        return -1;
    return (int64_t)e->offset + ZIP_LOCAL_SIZE + get16(head + 26)
           + get16(head + 28);
}

static int write_all(int handle, const void *data, int64_t n)
{
    return (int64_t)bdos_call3(0x40, handle, (uint64_t)data, n) == n ? 0 : -1;
}

// This part is the same in both headers
static uint8_t *put_common(uint8_t *p, const struct zip_entry *e)
{
    p = put16(p, e->needs);
    p = put16(p, e->flags);
    p = put16(p, e->method);
    p = put16(p, e->time);
    p = put16(p, e->date);
    p = put32(p, e->crc);
    p = put32(p, e->packed);
    p = put32(p, e->size);
    return put16(p, strlen(e->name));
}

int zip_write_local(int handle, const struct zip_entry *e)
{
    uint8_t head[ZIP_LOCAL_SIZE], *p = put32(head, ZIP_LOCAL);
    p = put_common(p, e);
    put16(p, 0);
    if (write_all(handle, head, sizeof head) != 0) return -1;
    return write_all(handle, e->name, strlen(e->name));
}

int zip_write_end(int handle, const struct zip *z)
{
    int64_t start = bdos_call3(0x42, handle, 0, SEEK_FROM_POS);
    uint32_t count = 0;
    for (int i = 0; i < z->count; i++) {
        const struct zip_entry *e = &z->list[i];
        uint8_t head[ZIP_CENTRAL_SIZE], *p = put32(head, ZIP_CENTRAL);
        if (e->deleted) continue;
        count++;
        p = put16(p, e->made_by);
        p = put_common(p, e);
        p = put16(p, e->extra_size);
        p = put16(p, e->comment_size);
        p = put32(p, 0);                        // number of the disk, type
        p = put32(p, e->attr);
        put32(p, e->offset);
        if (write_all(handle, head, sizeof head) != 0
            || write_all(handle, e->name, strlen(e->name)) != 0
            || (e->extra && write_all(handle, e->extra, e->extra_size
                                                        + e->comment_size)))
            return -1;
    }
    int64_t stop = bdos_call3(0x42, handle, 0, SEEK_FROM_POS);
    uint8_t end[ZIP_END_SIZE], *p = put32(end, ZIP_END);
    p = put32(p, 0);
    p = put16(p, count);
    p = put16(p, count);
    p = put32(p, stop - start);
    p = put32(p, start);
    put16(p, 0);
    if (count >= 0xFFFF || stop >= 0xFFFFFFFF) return -1;
    return write_all(handle, end, sizeof end);
}
