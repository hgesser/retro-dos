// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// zip.h: structure of ZIP files, for zip and unzip
//
// Every file is preceded by a short header. At the end of the ZIP file there is
// a directory with all details, and finally its position

#pragma once
#include <stdint.h>

#define ZIP_LOCAL   0x04034B50  // starts the header before a file
#define ZIP_CENTRAL 0x02014B50  // an entry in the directory
#define ZIP_END     0x06054B50  // the end

#define ZIP_LOCAL_SIZE   30     // fixed parts in bytes
#define ZIP_CENTRAL_SIZE 46
#define ZIP_END_SIZE     22

#define ZIP_STORED  0           // methods
#define ZIP_DEFLATE 8
#define ZIP_BZIP2   12
#define ZIP_XZ      95

#define ZIP_ENCRYPTED 0x0001    // properties
#define ZIP_UTF8      0x0800

struct zip_entry {
    uint16_t flags, method, time, date;
    uint32_t crc;
    uint32_t packed, size;      // size packed and unpacked
    uint32_t attr;              // the DOS attributes at the bottom
    uint32_t offset;            // position of the header before the file
    char    *name;              // as in the archive, usually UTF-8
    uint8_t *extra;             // extras of other programs and comment,
    uint16_t extra_size, comment_size;  // we pass them on unchanged
    uint16_t made_by, needs;
    int      deleted;           // only for zip
};

struct zip {
    struct zip_entry *list;
    int count, room;
};

#define ZIP_BAD    -1           // not a ZIP file or damaged
#define ZIP_BIG    -2           // ZIP64, not supported
#define ZIP_MEMORY -3

const char *zip_error(int error);

// Read the directory of an open file, 0 = OK
int  zip_read(int handle, struct zip *z);
struct zip_entry *zip_add(struct zip *z);       // new empty entry
// Start of the data of an entry, -1 = damaged
int64_t zip_data(int handle, const struct zip_entry *e);
// Write headers, return 0 = OK
int  zip_write_local(int handle, const struct zip_entry *e);
int  zip_write_end(int handle, const struct zip *z);
