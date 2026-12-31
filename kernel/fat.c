// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fat.c: read and write FAT32

#include "bios.h"
#include "bdos.h"
#include "clock.h"
#include "cp437.h"
#include "fat.h"

// shared buffer, only valid until the next read
static uint8_t  sector[512];
static int      sector_dev = -1;        // what it currently holds,
static uint32_t sector_block;           // -1 = nothing valid

// Read a block into sector, unless it is already there
static int load_sector(int dev, uint32_t block)
{
    if (dev == sector_dev && block == sector_block) return 0;
    sector_dev = -1;
    if (bios.read_blocks(dev, block, 1, sector) != 0) return -1;
    sector_dev   = dev;
    sector_block = block;
    return 0;
}

// Use the buffer for a block that will be written completely anew
static void claim_sector(int dev, uint32_t block)
{
    sector_dev   = dev;
    sector_block = block;
}

// These blocks will be written without the buffer
static void forget_sector(int dev, uint32_t block, uint32_t count)
{
    if (dev == sector_dev && sector_block - block < count) sector_dev = -1;
}

// write a changed buffer back
static int store_sector(void)
{
    if (bios.write_blocks(sector_dev, sector_block, 1, sector) == 0) return 0;
    sector_dev = -1;                // the medium does not contain this
    return -1;
}

// Read numbers, lowest byte first
static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

static void put16(uint8_t *p, uint32_t v)
{
    p[0] = v;
    p[1] = v >> 8;
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, v);
    put16(p + 2, v >> 16);
}

// Read the FSInfo block into sector, 0 = valid
static int load_info(const struct volume *v)
{
    if (load_sector(v->dev, v->info_block) != 0) return -1;
    return get32(&sector[0]) == 0x41615252
           && get32(&sector[484]) == 0x61417272 ? 0 : -1;
}

// Does a FAT32 start with this block? According to Microsoft the name in the
// boot sector is not reliable, so we check the values ourselves
int fat_is_boot(const uint8_t *b)
{
    return (b[0] == 0xEB || b[0] == 0xE9) && get16(&b[510]) == 0xAA55
           && get16(&b[11]) == 512                  // bytes per block
           && b[13] != 0 && (b[13] & (b[13] - 1)) == 0  // blocks per cluster
           && get16(&b[14]) != 0                    // reserved blocks
           && (b[16] == 1 || b[16] == 2)            // number of FATs
           && get16(&b[17]) == 0 && get16(&b[22]) == 0  // otherwise FAT12/16
           && get32(&b[36]) != 0                    // size of a FAT
           && get32(&b[44]) >= 2;                   // root directory
}

int fat_mount(struct volume *v, int dev, uint32_t part)
{
    v->cluster_size = 0;
    sector_dev = -1;                // could be a new medium
    if (load_sector(dev, part) != 0 || !fat_is_boot(sector)) return -1;
    uint64_t used = get16(&sector[14])
                    + (uint64_t)sector[16] * get32(&sector[36]);
    if (used >= get32(&sector[32])) return -1;      // no room for data

    static uint32_t mounts = 0;
    v->mount        = ++mounts;
    v->dev          = dev;
    v->fat_start    = part + get16(&sector[14]);       // + reserved blocks
    v->data_start   = v->fat_start + sector[16] * get32(&sector[36]);
                                        // number of FATs * size of a FAT
    v->root_cluster = get32(&sector[44]);
    v->info_block   = part + get16(&sector[48]);
    v->cluster_count = (get32(&sector[32]) - (v->data_start - part))
                       / sector[13];
    v->cluster_size = sector[13];
    v->fat_count    = sector[16];
    v->fat_size     = get32(&sector[36]);
    v->free         = FREE_UNKNOWN;
    v->next_free    = 2;

    // Usually the FSInfo block already contains the number of free clusters
    if (load_info(v) == 0) {
        if (get32(&sector[488]) <= v->cluster_count)
            v->free = get32(&sector[488]);
        if (get32(&sector[492]) < v->cluster_count + 2)
            v->next_free = get32(&sector[492]);
        if (v->next_free < 2)
            v->next_free = 2;
    }
    return 0;
}

// Cluster numbers start at 2
static uint32_t cluster_block(const struct volume *v, uint32_t cluster)
{
    return v->data_start + (cluster - 2) * v->cluster_size;
}

// next cluster of the chain, 0 = end (overwrites sector)
static uint32_t next_cluster(const struct volume *v, uint32_t cluster)
{
    // 128 entries of 4 bytes per block
    if (load_sector(v->dev, v->fat_start + cluster / 128) != 0)
        return 0;
    uint32_t next = get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
    if (next < 2 || next >= 0x0FFFFFF7)     // defective or end
        return 0;
    return next;
}

static char from_unicode(uint32_t u)
{
    uint8_t c = cp437_from_unicode(u);
    return c || u == 0 ? c : '_';       // not in CP437
}

// Upper case, also for umlauts in CP437
static uint8_t upper(uint8_t c)
{
    if (c >= 'a' && c <= 'z') return c - ('a' - 'A');
    switch (c) {
        case 0x84: return 0x8E;         // ä
        case 0x94: return 0x99;         // ö
        case 0x81: return 0x9A;         // ü
        case 0x82: return 0x90;         // é
        case 0x86: return 0x8F;         // å
        case 0x87: return 0x80;         // ç
        case 0x91: return 0x92;         // æ
        case 0xA4: return 0xA5;         // ñ
    }
    return c;
}

int same_name(const char *a, const char *b)
{
    while (*a && upper(*a) == upper(*b)) { a++; b++; }
    return upper(*a) == upper(*b);
}

// * stands for any number of characters, ? for one
int match_name(const char *p, const char *n)
{
    const char *star = 0, *back = 0;    // last star, matching position

    while (*n) {
        if (*p == '*') {
            star = p++;
            back = n;
        } else if (*p && (*p == '?' || upper(*p) == upper(*n))) {
            p++;
            n++;
        } else if (star) {              // the star takes one more
            p = star + 1;
            n = ++back;
        } else {
            return 0;
        }
    }
    while (*p == '*') p++;
    if (p[0] == '.' && p[1] == '*' && p[2] == 0)
        return 1;                       // *.* also matches without an extension
    return *p == 0;
}

// Checksum of the short name, it is in every part of the long one
static uint8_t lfn_checksum(const uint8_t *short_name)
{
    uint8_t sum = 0;
    for (int i = 0; i < 11; i++)
        sum = (sum >> 1 | sum << 7) + short_name[i];
    return sum;
}

// Places of the 13 characters in a part
static const uint8_t lfn_offset[13] = {
    1, 3, 5, 7, 9, 14, 16, 18, 20, 22, 24, 28, 30
};

// Copy the 13 characters of a part to name, nr counts from 1
static void lfn_part(char *name, int nr, const uint8_t *e)
{
    int pos = (nr - 1) * 13;
    for (int i = 0; i < 13 && pos < FAT_NAME_SIZE - 1; i++) {
        uint32_t u = get16(&e[lfn_offset[i]]);
        if (u == 0xFFFF) u = 0;         // filler after the end
        name[pos++] = from_unicode(u);
    }
}

// "HELLO   COM" -> "HELLO.COM". Newer systems remember in byte 12 whether name
// (0x08) and extension (0x10) are in lower case
static void copy_short(char *dst, const uint8_t *e, uint8_t flags)
{
    for (int i = 0; i < 11; i++) {
        if (e[i] == ' ') continue;
        if (i >= 8 && (i == 8 || e[i - 1] == ' ')) *dst++ = '.';
        uint8_t c = e[i];
        if (i == 0 && c == 0x05) c = 0xE5;      // 0xE5 would mean deleted
        if ((flags & (i < 8 ? 0x08 : 0x10)) && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        *dst++ = c;
    }
    *dst = 0;
}

// next raw entry (32 bytes), 0 = end. It is in sector, so it is only valid
// until the next read
static const uint8_t *next_raw(const struct volume *v, struct dir_pos *p)
{
    while (p->cluster != 0) {
        if (p->index == v->cluster_size * 16) {     // 16 entries per block
            p->cluster = next_cluster(v, p->cluster);
            p->index = 0;
            continue;
        }
        uint32_t block = cluster_block(v, p->cluster) + p->index / 16;
        if (load_sector(v->dev, block) != 0)
            break;
        const uint8_t *e = &sector[p->index % 16 * 32];
        p->index++;
        if (e[0] == 0x00) break;        // end of the directory
        return e;
    }
    p->cluster = 0;
    return 0;
}

// Next file or directory, 0 = end. The parts of a long name come before the
// short entry, the last part first
int fat_next(const struct volume *v, struct dir_pos *p, struct fat_entry *f)
{
    int     left = -1;          // missing parts, -1 = no long name
    uint8_t sum = 0;
    const uint8_t *e;

    while ((e = next_raw(v, p))) {
        struct dir_pos here = { p->cluster, p->index - 1 };
        if (e[0] == 0xE5) {             // deleted
            left = -1;
            continue;
        }
        if ((e[11] & 0x3F) == ATTR_LFN) {
            int nr = e[0] & 0x1F;
            if (e[0] & 0x40) {          // last part, this is where it starts
                left = nr >= 1 && nr <= 20 ? nr : -1;
                sum = e[13];
                f->start = here;
                f->slots = nr + 1;
                f->name[nr * 13 < FAT_NAME_SIZE ? nr * 13
                                                : FAT_NAME_SIZE - 1] = 0;
            }
            if (left < 1 || nr != left || e[13] != sum) {
                left = -1;              // does not fit together
                continue;
            }
            lfn_part(f->name, nr, e);
            left--;
            continue;
        }
        if (e[11] & ATTR_LABEL) {
            left = -1;
            continue;
        }

        copy_short(f->short_name, e, 0);
        if (left != 0 || lfn_checksum(e) != sum) {
            copy_short(f->name, e, e[12]);      // no valid long name
            f->start = here;
            f->slots = 1;
        }
        f->pos     = here;
        f->attr    = e[11];
        f->cluster = get16(&e[20]) << 16 | get16(&e[26]);
        f->size    = get32(&e[28]);
        f->time    = get16(&e[22]);
        f->date    = get16(&e[24]);
        return 1;
    }
    return 0;
}

void fat_first(uint32_t dir, struct dir_pos *p)
{
    p->cluster = dir;
    p->index = 0;
}

// The volume label is a special entry in the root directory
void fat_label(const struct volume *v, char *label)
{
    struct dir_pos p;
    const uint8_t *e;
    int n = 0;

    fat_first(v->root_cluster, &p);
    while ((e = next_raw(v, &p))) {
        if (e[0] == 0xE5 || (e[11] & 0x3F) == ATTR_LFN) continue;
        if (!(e[11] & ATTR_LABEL)) continue;
        for (int i = 0; i < 11; i++) {
            label[i] = e[i];
            if (e[i] != ' ') n = i + 1;     // remove trailing spaces
        }
        break;
    }
    label[n] = 0;
}

uint32_t fat_free(struct volume *v)
{
    if (v->free != FREE_UNKNOWN) return v->free;

    // count the zeros in the FAT
    uint32_t count = 0;
    for (uint32_t c = 0; c < v->cluster_count + 2; c++) {
        if (load_sector(v->dev, v->fat_start + c / 128) != 0)
            return count;
        if (c >= 2 && (get32(&sector[c % 128 * 4]) & 0x0FFFFFFF) == 0)
            count++;
    }
    v->free = count;
    return count;
}

int fat_find(const struct volume *v, uint32_t dir, const char *name,
             struct fat_entry *f)
{
    struct dir_pos p;
    fat_first(dir, &p);
    while (fat_next(v, &p, f)) {
        if (same_name(name, f->name) || same_name(name, f->short_name))
            return 0;
    }
    return -1;
}

void fat_open(struct fat_cursor *c, const struct fat_entry *f)
{
    c->first   = f->cluster;
    c->size    = f->size;
    c->cluster = 0;
    c->index   = 0;
}

int64_t fat_read_at(const struct volume *v, struct fat_cursor *c,
                    uint32_t pos, void *dst, uint64_t n)
{
    const uint32_t cluster_bytes = v->cluster_size * 512;
    uint8_t *d = dst;

    if (pos >= c->size) return 0;
    if (n > c->size - pos) n = c->size - pos;

    uint64_t left = n;
    while (left > 0) {
        // go to the right cluster, backwards only from the start
        uint32_t want = pos / cluster_bytes;
        if (c->cluster == 0 || want < c->index) {
            c->cluster = c->first;
            c->index = 0;
        }
        while (c->cluster != 0 && c->index < want) {
            c->cluster = next_cluster(v, c->cluster);
            c->index++;
        }
        if (c->cluster < 2) return -1;      // chain ends too early

        uint32_t block = cluster_block(v, c->cluster)
                         + pos % cluster_bytes / 512;
        uint32_t offset = pos % 512;
        if (offset == 0 && left >= 512) {   // whole blocks, without a detour
            uint32_t count = v->cluster_size - pos % cluster_bytes / 512;
            while (count < left / 512) {
                uint32_t next = next_cluster(v, c->cluster);
                if (next != c->cluster + 1) break;
                c->cluster = next;
                c->index++;
                count += v->cluster_size;
            }
            if (count > left / 512) count = left / 512;
            if (bios.read_blocks(v->dev, block, count, d) != 0) return -1;
            d    += count * 512;
            pos  += count * 512;
            left -= count * 512;
            continue;
        }
        if (load_sector(v->dev, block) != 0) return -1;
        uint32_t part = 512 - offset;       // rest of this block
        if (part > left) part = left;
        for (uint32_t i = 0; i < part; i++)
            *d++ = sector[offset + i];
        pos  += part;
        left -= part;
    }
    return n;
}

int fat_read(const struct volume *v, const struct fat_entry *f, void *dst)
{
    struct fat_cursor c;
    fat_open(&c, f);
    return fat_read_at(v, &c, 0, dst, f->size) == f->size ? 0 : -1;
}

// ---- Writing ----

// Read an entry of the FAT, -1 = error
static int64_t get_fat(const struct volume *v, uint32_t cluster)
{
    if (cluster < 2 || cluster >= v->cluster_count + 2) return -1;
    if (load_sector(v->dev, v->fat_start + cluster / 128) != 0) return -1;
    return get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
}

// Write the block of the FAT in sector to all copies
static int store_fat(const struct volume *v)
{
    for (uint32_t i = 0; i < v->fat_count; i++)
        if (bios.write_blocks(v->dev, sector_block + i * v->fat_size, 1,
                              sector) != 0) {
            sector_dev = -1;
            return -1;
        }
    return 0;
}

// Change an entry of the FAT, but only in sector, where it already is
static void change_fat(uint32_t cluster, uint32_t value)
{
    uint8_t *p = &sector[cluster % 128 * 4];
    put32(p, (get32(p) & 0xF0000000) | value);  // the upper 4 bits stay
}

static int put_fat(const struct volume *v, uint32_t cluster, uint32_t value)
{
    if (get_fat(v, cluster) < 0) return -1;     // also reads the block
    change_fat(cluster, value);
    return store_fat(v);
}

#define CHAIN_END 0x0FFFFFFF

// Take a free cluster and append it to prev (0 = new chain), and up to wanted of them if
// they follow each other. Their entries are in one block of the FAT, so it only has to be
// written once. 0 = no more room or error
static uint32_t allocate(struct volume *v, uint32_t prev, uint32_t wanted)
{
    uint32_t c = v->next_free;
    for (uint32_t i = 0; i < v->cluster_count; i++, c++) {
        if (c >= v->cluster_count + 2) c = 2;       // start over from the
                                                    // beginning
        int64_t value = get_fat(v, c);
        if (value < 0) return 0;
        if (value != 0) continue;

        uint32_t last = c;
        while (last - c + 1 < wanted && (last + 1) % 128 != 0
               && get_fat(v, last + 1) == 0) last++;
        for (uint32_t k = c; k < last; k++) change_fat(k, k + 1);
        change_fat(last, CHAIN_END);
        int together = prev && prev / 128 == c / 128;
        if (together) change_fat(prev, c);
        if (store_fat(v) != 0 || (prev && !together && put_fat(v, prev, c) != 0)) {
            v->free = FREE_UNKNOWN;
            return 0;
        }
        v->next_free = last + 1;
        if (v->free != FREE_UNKNOWN) v->free -= last - c + 1;
        return c;
    }
    return 0;
}

int fat_release(struct volume *v, uint32_t first)
{
    uint32_t c = first;
    while (c >= 2 && c < v->cluster_count + 2) {
        // All that are in the same block of the FAT, then write it once
        const uint32_t block = c / 128;
        uint32_t count = 0, lowest = v->next_free;
        int64_t next = 0;
        while (c >= 2 && c < v->cluster_count + 2 && c / 128 == block) {
            next = get_fat(v, c);
            if (next < 0) return ERR_NOT_FOUND;
            if (next == 0) break;                   // was already free
            change_fat(c, 0);
            count++;
            if (c < lowest) lowest = c;
            c = next;
        }
        if (count > 0 && store_fat(v) != 0) {
            v->free = FREE_UNKNOWN;
            return ERR_NOT_FOUND;
        }
        if (v->free != FREE_UNKNOWN) v->free += count;
        v->next_free = lowest;
        if (next == 0) break;
    }
    return 0;
}

int fat_flush(struct volume *v)
{
    if (load_info(v) != 0) return 0;                // does not exist here
    put32(&sector[488], v->free);
    put32(&sector[492], v->next_free);
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int64_t fat_write_at(struct volume *v, struct fat_cursor *c,
                     uint32_t pos, const void *src, uint64_t n)
{
    static const uint8_t zeros[512];
    const uint32_t cluster_bytes = v->cluster_size * 512;
    const uint8_t *s = src;

    // jumped past the end: fill the gap with zeros
    while (c->size < pos) {
        uint32_t gap = pos - c->size, block_left = 512 - c->size % 512;
        if (gap > block_left) gap = block_left;
        if (fat_write_at(v, c, c->size, zeros, gap) != gap) return 0;
    }
    if (n > 0xFFFFFFFF - pos) n = 0xFFFFFFFF - pos;     // at most 4 GB

    uint64_t left = n;
    // Number of the last cluster that we need
    const uint32_t last = n ? (uint32_t)((pos + n - 1) / cluster_bytes) : 0;
    while (left > 0) {
        if (c->first == 0) {                        // file was empty
            c->first = allocate(v, 0, last + 1);
            if (c->first == 0) break;
            c->cluster = 0;
        }
        uint32_t want = pos / cluster_bytes;
        if (c->cluster == 0 || want < c->index) {
            c->cluster = c->first;
            c->index = 0;
        }
        while (c->index < want) {
            int64_t next = get_fat(v, c->cluster);
            if (next >= 0x0FFFFFF8)                 // extend the chain
                next = allocate(v, c->cluster, last - c->index);
            if (next < 2) return n - left;          // full or error
            c->cluster = next;
            c->index++;
        }

        uint32_t block = cluster_block(v, c->cluster)
                         + pos % cluster_bytes / 512;
        uint32_t offset = pos % 512;
        if (offset == 0 && left >= 512) {           // whole blocks, without a detour
            uint32_t count = v->cluster_size - pos % cluster_bytes / 512;
            while (count < left / 512) {
                int64_t next = get_fat(v, c->cluster);
                if (next >= 0x0FFFFFF8)
                    next = allocate(v, c->cluster, last - c->index);
                if (next != c->cluster + 1) break;  // the rest in the next round
                c->cluster = next;
                c->index++;
                count += v->cluster_size;
            }
            if (count > left / 512) count = left / 512;
            forget_sector(v->dev, block, count);
            if (bios.write_blocks(v->dev, block, count, s) != 0) break;
            s    += count * 512;
            pos  += count * 512;
            left -= count * 512;
            if (pos > c->size) c->size = pos;
            continue;
        }
        uint32_t part = 512 - offset;
        if (part > left) part = left;
        if (load_sector(v->dev, block) != 0) break;
        for (uint32_t i = 0; i < part; i++)
            sector[offset + i] = *s++;
        if (store_sector() != 0) break;

        pos  += part;
        left -= part;
        if (pos > c->size) c->size = pos;
    }
    return n - left;
}

// ---- Creating and deleting entries ----

// Read the block with this slot into sector, 0 = error
static uint8_t *load_slot(const struct volume *v, const struct dir_pos *p)
{
    uint32_t block = cluster_block(v, p->cluster) + p->index / 16;
    if (load_sector(v->dev, block) != 0) return 0;
    return &sector[p->index % 16 * 32];
}

// one slot further, 0 = the directory ends here
static int next_slot(const struct volume *v, struct dir_pos *p)
{
    if (++p->index < v->cluster_size * 16) return 1;
    p->index = 0;
    p->cluster = next_cluster(v, p->cluster);
    return p->cluster != 0;
}

static int contains(const char *set, char c)
{
    for (; *set; set++)
        if (*set == c) return 1;
    return 0;
}

// Check and copy the name. Dots and spaces at the end are dropped, as in
// Windows 95
static int clean_name(char *dst, const char *src)
{
    int n = 0, end = 0;
    for (; *src == ' '; src++)
        ;
    for (; *src; src++) {
        if ((uint8_t)*src < 0x20 || contains("\"*/:<>?\\|", *src))
            return ERR_NAME;
        if (n == FAT_NAME_SIZE - 1) return ERR_NAME;
        dst[n++] = *src;
        if (*src != '.' && *src != ' ') end = n;
    }
    dst[end] = 0;
    if (same_name(dst, "con") || same_name(dst, "nul"))
        return ERR_NAME;                    // these are devices
    return end > 0 ? 0 : ERR_NAME;
}

// "A long name.html" -> "ALONGNAMHTM". Returns 1 if nothing was lost
static int make_short(uint8_t *dst, const char *name)
{
    const char *dot = 0;
    int n = 0, exact = 1;

    for (int i = 0; i < 11; i++)
        dst[i] = ' ';
    while (*name == '.') {                  // ".profile"
        name++;
        exact = 0;
    }
    for (const char *s = name; *s; s++)
        if (*s == '.') dot = s;             // the last dot counts

    int limit = 8;
    for (const char *s = name; *s; s++) {
        if (s == dot) {
            n = 8;
            limit = 11;
            continue;
        }
        if (*s == ' ' || *s == '.' || n == limit) {
            exact = 0;
            continue;
        }
        if (contains("+,;=[]", *s)) {
            dst[n++] = '_';
            exact = 0;
        } else {
            dst[n++] = upper(*s);
        }
    }
    if (dst[0] == 0xE5) dst[0] = 0x05;      // 0xE5 would mean deleted
    return exact;
}

static int same_pos(const struct dir_pos *a, const struct dir_pos *b)
{
    return a->cluster == b->cluster && a->index == b->index;
}

// skip: ignore this entry because it is about to go away, or 0
static int short_exists(const struct volume *v, uint32_t dir,
                        const uint8_t *short_name, const struct dir_pos *skip)
{
    struct dir_pos p;
    const uint8_t *e;

    fat_first(dir, &p);
    while ((e = next_raw(v, &p))) {
        struct dir_pos here = { p.cluster, p.index - 1 };
        if (e[0] == 0xE5 || (e[11] & ATTR_LABEL)) continue;
        if (skip && same_pos(&here, skip)) continue;
        int i = 0;
        while (i < 11 && e[i] == short_name[i]) i++;
        if (i == 11) return 1;
    }
    return 0;
}

// "ALONGNAMHTM" -> "ALONGN~1HTM", with the first free number
static int number_short(const struct volume *v, uint32_t dir, uint8_t *name,
                        const struct dir_pos *skip)
{
    uint8_t base[8];
    int length = 0;
    for (int i = 0; i < 8; i++) {
        base[i] = name[i];
        if (base[i] != ' ') length = i + 1;
    }
    for (uint32_t nr = 1; nr < 1000000; nr++) {
        char digits[6];
        int n = 0;
        for (uint32_t x = nr; x > 0; x /= 10)
            digits[n++] = '0' + x % 10;

        int pos = length < 7 - n ? length : 7 - n;
        for (int i = 0; i < 8; i++)
            name[i] = i < pos ? base[i] : ' ';
        name[pos++] = '~';
        while (n > 0)
            name[pos++] = digits[--n];
        if (!short_exists(v, dir, name, skip)) return 0;
    }
    return ERR_FULL;
}

static int clear_cluster(const struct volume *v, uint32_t cluster)
{
    for (uint32_t b = 0; b < v->cluster_size; b++) {
        claim_sector(v->dev, cluster_block(v, cluster) + b);
        for (int i = 0; i < 512; i++)
            sector[i] = 0;
        if (store_sector() != 0) return -1;
    }
    return 0;
}

// Find need free slots in a row, if necessary extend the directory by a cluster
static int find_slots(struct volume *v, uint32_t dir, uint32_t need,
                      struct dir_pos *start)
{
    struct dir_pos p = { dir, 0 };
    uint32_t run = 0;
    int ended = 0;                      // after the end everything is free

    for (;;) {
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        if (e[0] == 0x00) ended = 1;
        if (ended || e[0] == 0xE5) {
            if (run == 0) *start = p;
            run++;
        } else {
            run = 0;
        }
        uint32_t cluster = p.cluster;
        int more = next_slot(v, &p);

        if (run == need) {
            // move the end behind the new entries
            if (ended && more) {
                e = load_slot(v, &p);
                if (!e) return ERR_NOT_FOUND;
                e[0] = 0x00;
                if (store_sector() != 0) return ERR_NOT_FOUND;
            }
            return 0;
        }
        if (!more) {
            if (get_fat(v, cluster) < 0x0FFFFFF8)
                return ERR_NOT_FOUND;       // read error, not the end
            p.cluster = allocate(v, cluster, 1);
            p.index = 0;
            if (p.cluster == 0) return ERR_FULL;
            if (clear_cluster(v, p.cluster) != 0) return ERR_NOT_FOUND;
        }
    }
}

// Write part nr of a long name into a slot
static void write_lfn(uint8_t *e, const char *name, int length,
                      int nr, int parts, uint8_t sum)
{
    for (int i = 0; i < 32; i++)
        e[i] = 0;
    e[0]  = nr | (nr == parts ? 0x40 : 0);
    e[11] = ATTR_LFN;
    e[13] = sum;
    for (int i = 0; i < 13; i++) {
        int pos = (nr - 1) * 13 + i;
        uint32_t u = 0xFFFF;                    // filler
        if (pos < length) {
            uint8_t c = name[pos];
            u = cp437_to_unicode(c);
        } else if (pos == length) {
            u = 0;
        }
        put16(&e[lfn_offset[i]], u);
    }
}

// Prepare a short entry with the current time, still without a name
static void make_raw(uint8_t *raw, uint8_t attr, uint32_t cluster,
                     struct fat_entry *f)
{
    f->attr    = attr;
    f->cluster = cluster;
    f->size    = 0;
    clock_fat(&f->date, &f->time);

    for (int i = 0; i < 32; i++)
        raw[i] = 0;
    raw[11] = attr;
    put16(&raw[14], f->time);                   // created
    put16(&raw[16], f->date);
    put16(&raw[18], f->date);                   // last access
    put16(&raw[20], cluster >> 16);
    put16(&raw[22], f->time);                   // last change
    put16(&raw[24], f->date);
    put16(&raw[26], cluster);
}

// Write the entry raw to dir under a new name. Fills in the names and the slots
// in f
static int new_entry(struct volume *v, uint32_t dir, const char *name,
                     const uint8_t *raw, const struct dir_pos *skip,
                     struct fat_entry *f)
{
    uint8_t short_name[11];
    struct fat_entry other;
    struct dir_pos p;

    int r = clean_name(f->name, name);
    if (r != 0) return r;

    fat_first(dir, &p);
    while (fat_next(v, &p, &other)) {
        if (skip && same_pos(&other.pos, skip)) continue;
        if (same_name(f->name, other.name)
            || same_name(f->name, other.short_name))
            return ERR_EXISTS;
    }
    if (!make_short(short_name, f->name)
        || short_exists(v, dir, short_name, skip)) {
        r = number_short(v, dir, short_name, skip);
        if (r != 0) return r;
    }
    copy_short(f->short_name, short_name, 0);

    // A long name is only unnecessary if both are exactly the same
    int length = 0, same = 1;
    for (; f->name[length]; length++)
        if (length > 12 || f->name[length] != f->short_name[length]) same = 0;
    if (length > 12 || f->short_name[length] != 0) same = 0;
    int parts = same ? 0 : (length + 12) / 13;

    r = find_slots(v, dir, parts + 1, &f->start);
    if (r != 0) return r;

    p = f->start;
    uint8_t sum = lfn_checksum(short_name);
    for (int nr = parts; nr > 0; nr--) {        // last part first
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        write_lfn(e, f->name, length, nr, parts, sum);
        if (store_sector() != 0) return ERR_NOT_FOUND;
        next_slot(v, &p);
    }
    f->slots = parts + 1;
    f->pos   = p;

    uint8_t *e = load_slot(v, &p);
    if (!e) return ERR_NOT_FOUND;
    for (int i = 0; i < 32; i++)
        e[i] = i < 11 ? short_name[i] : raw[i];
    e[12] = 0;                                  // lower case the NT way
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int fat_create(struct volume *v, uint32_t dir, const char *name,
               uint8_t attr, struct fat_entry *f)
{
    uint8_t raw[32];
    make_raw(raw, attr, 0, f);
    int r = new_entry(v, dir, name, raw, 0, f);
    return r != 0 ? r : fat_flush(v);
}

// ".." names cluster 0 for the root directory
static uint32_t parent_cluster(const struct volume *v, uint32_t dir)
{
    return dir == v->root_cluster ? 0 : dir;
}

int fat_mkdir(struct volume *v, uint32_t dir, const char *name)
{
    struct fat_entry f;
    uint8_t raw[32];

    uint32_t cluster = allocate(v, 0, 1);
    if (cluster == 0) return ERR_FULL;
    make_raw(raw, ATTR_DIR, cluster, &f);

    int r = ERR_NOT_FOUND;
    if (clear_cluster(v, cluster) == 0) {
        struct dir_pos p = { cluster, 0 };
        uint8_t *e = load_slot(v, &p);
        if (e) {
            for (int i = 0; i < 32; i++) {
                e[i]      = i == 0 ? '.' : i < 11 ? ' ' : raw[i];
                e[32 + i] = i <= 1 ? '.' : i < 11 ? ' ' : raw[i];
            }
            put16(&e[32 + 20], parent_cluster(v, dir) >> 16);
            put16(&e[32 + 26], parent_cluster(v, dir));
            if (store_sector() == 0)
                r = new_entry(v, dir, name, raw, 0, &f);
        }
    }
    if (r != 0) fat_release(v, cluster);
    int flushed = fat_flush(v);
    return r != 0 ? r : flushed;
}

int fat_empty(const struct volume *v, uint32_t dir)
{
    struct dir_pos p = { dir, 0 };
    for (;;) {
        const uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        if (e[0] == 0x00) return 0;             // everything after it is free
        if (e[0] != 0xE5 && e[0] != '.' && !(e[11] & ATTR_LABEL))
            return ERR_NOT_EMPTY;
        uint32_t cluster = p.cluster;
        if (!next_slot(v, &p))
            return get_fat(v, cluster) >= 0x0FFFFFF8 ? 0 : ERR_NOT_FOUND;
    }
}

// Mark the slots of an entry as deleted
static int remove_entry(const struct volume *v, const struct fat_entry *f)
{
    struct dir_pos p = f->start;
    for (uint32_t i = 0; i < f->slots; i++) {
        uint8_t *e = load_slot(v, &p);
        if (!e) return ERR_NOT_FOUND;
        e[0] = 0xE5;
        if (store_sector() != 0) return ERR_NOT_FOUND;
        if (i + 1 < f->slots && !next_slot(v, &p)) break;
    }
    return 0;
}

int fat_rename(struct volume *v, const struct fat_entry *old,
               uint32_t dir, const char *name)
{
    struct fat_entry f;
    uint8_t raw[32];

    const uint8_t *e = load_slot(v, &old->pos);
    if (!e) return ERR_NOT_FOUND;
    for (int i = 0; i < 32; i++)
        raw[i] = e[i];

    // First the new entry, then the old one goes. If creating it fails,
    // everything is still there
    int r = new_entry(v, dir, name, raw, &old->pos, &f);
    if (r == 0) r = remove_entry(v, old);

    if (r == 0 && (old->attr & ATTR_DIR)) {     // ".." points upwards
        struct dir_pos p = { old->cluster, 1 };
        uint8_t *up = load_slot(v, &p);
        if (!up) return ERR_NOT_FOUND;
        if (up[0] == '.' && up[1] == '.') {
            put16(&up[20], parent_cluster(v, dir) >> 16);
            put16(&up[26], parent_cluster(v, dir));
            if (store_sector() != 0) return ERR_NOT_FOUND;
        }
    }
    int flushed = fat_flush(v);
    return r != 0 ? r : flushed;
}

int fat_update(struct volume *v, const struct fat_entry *f)
{
    uint8_t *e = load_slot(v, &f->pos);
    if (!e) return ERR_NOT_FOUND;
    e[11] = f->attr;
    put16(&e[18], f->date);                     // last access
    put16(&e[20], f->cluster >> 16);
    put16(&e[22], f->time);                     // last change
    put16(&e[24], f->date);
    put16(&e[26], f->cluster);
    put32(&e[28], f->size);
    return store_sector() == 0 ? 0 : ERR_NOT_FOUND;
}

int fat_delete(struct volume *v, const struct fat_entry *f)
{
    int r = remove_entry(v, f);
    if (r == 0) r = fat_release(v, f->cluster);
    return r != 0 ? r : fat_flush(v);
}
