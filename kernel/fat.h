// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fat.h

#pragma once
#include <stdint.h>

#define FREE_UNKNOWN 0xFFFFFFFF

// a FAT32 partition on a device
struct volume {
    int      dev;               // device number for the BIOS
    uint32_t fat_start;         // first block of the FAT
    uint32_t data_start;        // block of cluster 2
    uint32_t root_cluster;      // start of the root directory
    uint32_t cluster_size;      // blocks per cluster, 0 = not in use
    uint32_t cluster_count;     // number of clusters
    uint32_t info_block;        // FSInfo, tells the free clusters
    uint32_t fat_size;          // blocks of a FAT
    uint32_t fat_count;         // number of FAT copies
    uint32_t free;              // free clusters, FREE_UNKNOWN = count
    uint32_t next_free;         // look for free clusters from here on
    uint32_t mount;             // different at every mount, 0 = gone
};

// Does this block contain the boot sector of a FAT32?
int  fat_is_boot(const uint8_t *block);
// Mount the partition that starts at block start, 0 = OK
int  fat_mount(struct volume *v, int dev, uint32_t start);

#define FAT_NAME_SIZE 256       // 255 characters and the final 0

#define ATTR_READONLY 0x01
#define ATTR_HIDDEN 0x02
#define ATTR_SYSTEM 0x04
#define ATTR_LABEL  0x08        // volume label
#define ATTR_DIR    0x10
#define ATTR_ARCHIVE 0x20       // changed since the last backup
#define ATTR_LFN    0x0F        // part of a long name

// Position in a directory
struct dir_pos {
    uint32_t cluster;           // 0 = reached the end
    uint32_t index;             // entry within the cluster
};

// a directory entry, names in CP437
struct fat_entry {
    char     name[FAT_NAME_SIZE];   // long name, or else the short one
    char     short_name[13];        // always 8.3, e.g. "SHOPPI~1.TXT"
    uint8_t  attr;
    uint32_t cluster;               // first cluster
    uint32_t size;                  // size in bytes
    uint16_t date;                  // year-1980, month, day (7/4/5 bits)
    uint16_t time;                  // hour, minute, second/2 (5/6/5)
    struct dir_pos start;           // it starts here, with the long name
    struct dir_pos pos;             // slot of the short entry
    uint32_t slots;                 // slots of 32 bytes in use
};

// Walk through a directory starting at cluster dir: fat_first, then fat_next
// until it returns 0
void fat_first(uint32_t dir, struct dir_pos *p);
int  fat_next(const struct volume *v, struct dir_pos *p, struct fat_entry *f);

// Comparisons that ignore upper and lower case
int same_name(const char *a, const char *b);
int match_name(const char *pattern, const char *name);     // with * and ?

void     fat_label(const struct volume *v, char *label);    // 12 bytes
uint32_t fat_free(struct volume *v);                        // free clusters

// Find a file or directory in the directory dir, 0 = found. A match of the long
// or of the short name counts
int fat_find(const struct volume *v, uint32_t dir, const char *name,
             struct fat_entry *f);
// read a whole file to dst, 0 = OK
int fat_read(const struct volume *v, const struct fat_entry *f, void *dst);

// For reading in pieces: remembers which cluster we are at, so that we need not
// walk through the whole chain every time
struct fat_cursor {
    uint32_t first;             // first cluster of the file
    uint32_t size;              // size in bytes
    uint32_t cluster;           // current cluster, 0 = none yet
    uint32_t index;             // its index in the chain
};

void fat_open(struct fat_cursor *c, const struct fat_entry *f);
// read at most n bytes from position pos, returns the count, 0 = end of file,
// -1 = error
int64_t fat_read_at(const struct volume *v, struct fat_cursor *c,
                    uint32_t pos, void *dst, uint64_t n);

// From here on we write. Result 0 = OK, otherwise ERR_...

// create a new entry in the directory dir, with a long and a short name
int fat_create(struct volume *v, uint32_t dir, const char *name,
               uint8_t attr, struct fat_entry *f);
// create a new directory with the entries "." and ".."
int fat_mkdir(struct volume *v, uint32_t dir, const char *name);
// 0 = directory is empty, otherwise ERR_NOT_EMPTY
int fat_empty(const struct volume *v, uint32_t dir);
// rename an entry, also into another directory dir
int fat_rename(struct volume *v, const struct fat_entry *old,
               uint32_t dir, const char *name);
// delete an entry and free its clusters
int fat_delete(struct volume *v, const struct fat_entry *f);
// write cluster, size and time to the entry
int fat_update(struct volume *v, const struct fat_entry *f);
// free the clusters of a chain
int fat_release(struct volume *v, uint32_t first);
// write n bytes from position pos, the file grows as needed. Returns the count,
// less than n = disk full
int64_t fat_write_at(struct volume *v, struct fat_cursor *c,
                     uint32_t pos, const void *src, uint64_t n);
// write the number of free clusters to the FSInfo block
int fat_flush(struct volume *v);
