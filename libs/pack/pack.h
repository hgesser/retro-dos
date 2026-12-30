// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pack.h: common interface for gzip, bzip2 and xz
//
// Every method is a table of type struct pack_format. A program only contains
// the methods whose table it uses

#pragma once
#include <stddef.h>
#include <stdint.h>
#include <time.h>

#define PACK_OK       0
#define PACK_END      1         // end of the packed data
#define PACK_DAMAGED -1         // data is damaged
#define PACK_MEMORY  -2         // not enough memory
#define PACK_READ    -3         // read error
#define PACK_WRITE   -4         // write error
#define PACK_FULL    -5         // disk full
#define PACK_SHORT   -6         // data stops halfway
#define PACK_BREAK   -7         // Ctrl-C
#define PACK_UNKNOWN -8         // variant we cannot handle

const char *pack_error(int error);

// Settings for packing, everything may be 0
struct pack_info {
    int         level;          // 1 = fast to 9 = small, 0 = usual
    int64_t     size;           // size of the data if known, else 0
    const char *name;           // only gzip stores name and time
    time_t      time;
};

// ---- Methods ----

// Both sides move along: in and out point past what is done
struct pack_stream {
    const uint8_t *in;
    size_t         in_left;
    uint8_t       *out;
    size_t         out_left;
    void          *state;       // belongs to the method
};

struct pack_format {
    const char *name;
    const char *suffix;         // ".gz"
    const char *tar_suffix;     // ".tgz"
    const char *magic;          // the data starts with this, 0 = no signature
    size_t      magic_size;
    int         level;          // usual level
    // All return PACK_... With finish = 1 no more data follows
    int  (*compress_start)(struct pack_stream *s, const struct pack_info *i);
    int  (*compress)(struct pack_stream *s, int finish);
    void (*compress_stop)(struct pack_stream *s);
    int  (*expand_start)(struct pack_stream *s);
    int  (*expand)(struct pack_stream *s, int finish);
    void (*expand_stop)(struct pack_stream *s);
};

extern const struct pack_format pack_gzip, pack_bzip2, pack_xz;
extern const struct pack_format pack_deflate;       // gzip without header, for
                                                    // ZIP

// ---- Files ----

struct pack_file;

// Write packed, format = 0 writes unpacked. The result is 0 if there is not
// enough memory
struct pack_file *pack_writer(int handle, const struct pack_format *format,
                              const struct pack_info *info);
int      pack_write(struct pack_file *p, const void *data, size_t n);

// Read and unpack. formats is a list ending with 0, the right method is
// recognized by its signature. If none matches: not packed
struct pack_file *pack_reader(int handle,
                              const struct pack_format *const *formats);
// The same with a fixed method (0 = none) and only for limit bytes
struct pack_file *pack_reader_part(int handle, const struct pack_format *format,
                                   int64_t limit);
int64_t  pack_read(struct pack_file *p, void *data, size_t n);  // 0 = end
const struct pack_format *pack_format_of(const struct pack_file *p);

// Bytes in the packed file so far
int64_t  pack_bytes(const struct pack_file *p);
// Write the rest and clean up, the handle stays open
int      pack_finish(struct pack_file *p);

// Handle Ctrl-C ourselves, so that no half-finished files are left behind
void     pack_catch_break(void);
int      pack_break(void);              // 1 = was pressed

// ---- Main program of gzip, bzip2 and xz ----

int pack_main(int argc, char **argv, const struct pack_format *format);
