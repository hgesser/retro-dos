// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pack.c: write files packed and read them unpacked

#include <libintl.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "pack.h"

#define BUFFER 65536

struct pack_file {
    int                       handle;
    int                       writing;
    const struct pack_format *format;   // 0 = not packed
    struct pack_stream        s;
    int     started;            // the method has something to clean up
    int     error;
    int     ended;              // when reading: end of the packed data
    int     eof;                // when reading: end of the file
    int64_t limit;              // we may still read this many bytes
    int64_t bytes;
    uint8_t buffer[BUFFER];     // always the packed side
};

const char *pack_error(int error)
{
    switch (error) {
        case PACK_DAMAGED: return _("data is damaged");
        case PACK_MEMORY:  return _("not enough memory");
        case PACK_READ:    return _("read error");
        case PACK_WRITE:   return _("write error");
        case PACK_FULL:    return _("disk full");
        case PACK_SHORT:   return _("file is incomplete");
        case PACK_BREAK:   return _("cancelled");
        case PACK_UNKNOWN: return _("this method is not supported");
        default:           return _("error");
    }
}

void pack_catch_break(void)
{
    bdos_call(0x33, BREAK_HANDLE);
}

int pack_break(void)
{
    return bdos_call(0x33, BREAK_QUERY) != 0;
}

static struct pack_file *start(int handle, const struct pack_format *format)
{
    struct pack_file *p = malloc(sizeof *p);
    if (!p) return 0;
    memset(p, 0, offsetof(struct pack_file, buffer));
    p->handle = handle;
    p->format = format;
    return p;
}

// ---- Writing ----

static int put(struct pack_file *p, const void *data, size_t n)
{
    if (pack_break()) return PACK_BREAK;
    int64_t done = bdos_call3(0x40, p->handle, (uint64_t)data, n);
    if (done < 0) return done == ERR_FULL ? PACK_FULL : PACK_WRITE;
    p->bytes += done;
    return done < (int64_t)n ? PACK_FULL : PACK_OK;
}

// Write out the buffer and empty it
static int flush(struct pack_file *p)
{
    size_t n = BUFFER - p->s.out_left;
    p->s.out      = p->buffer;
    p->s.out_left = BUFFER;
    return n ? put(p, p->buffer, n) : PACK_OK;
}

struct pack_file *pack_writer(int handle, const struct pack_format *format,
                              const struct pack_info *info)
{
    static const struct pack_info usual;
    struct pack_file *p = start(handle, format);
    if (!p) return 0;
    p->writing    = 1;
    p->s.out      = p->buffer;
    p->s.out_left = BUFFER;
    if (format) {
        p->error   = format->compress_start(&p->s, info ? info : &usual);
        p->started = p->error == PACK_OK;
    }
    return p;
}

int pack_write(struct pack_file *p, const void *data, size_t n)
{
    if (p->error) return p->error;
    if (!p->format) {
        // Collect small pieces
        const uint8_t *from = data;
        while (n > 0 && !p->error) {
            size_t part = n < p->s.out_left ? n : p->s.out_left;
            memcpy(p->s.out, from, part);
            p->s.out += part;  p->s.out_left -= part;
            from += part;      n -= part;
            if (p->s.out_left == 0) p->error = flush(p);
        }
        return p->error;
    }
    p->s.in      = data;
    p->s.in_left = n;
    while (p->s.in_left > 0 && !p->error) {
        int r = p->format->compress(&p->s, 0);
        if (r < 0) p->error = r;
        else if (p->s.out_left == 0) p->error = flush(p);
    }
    return p->error;
}

// ---- Reading ----

// Fill the buffer again, leftovers stay at the start
static int fill(struct pack_file *p)
{
    if (pack_break()) return PACK_BREAK;
    memmove(p->buffer, p->s.in, p->s.in_left);
    p->s.in = p->buffer;
    while (!p->eof && p->s.in_left < BUFFER) {
        int64_t want = BUFFER - p->s.in_left;
        if (want > p->limit) want = p->limit;
        int64_t n = want == 0 ? 0
                  : (int64_t)bdos_call3(0x3F, p->handle, (uint64_t)p->buffer
                                                         + p->s.in_left, want);
        if (n < 0 && n != ERR_END) return PACK_READ;
        if (n <= 0) {
            p->eof = 1;
            break;
        }
        p->s.in_left += n;
        p->limit     -= n;
        p->bytes     += n;
    }
    return PACK_OK;
}

static int has_magic(const struct pack_file *p, const struct pack_format *f)
{
    return f->magic && p->s.in_left >= f->magic_size
           && memcmp(p->s.in, f->magic, f->magic_size) == 0;
}

static void start_expand(struct pack_file *p)
{
    if (p->error || !p->format) return;
    p->error   = p->format->expand_start(&p->s);
    p->started = p->error == PACK_OK;
}

struct pack_file *pack_reader(int handle,
                              const struct pack_format *const *formats)
{
    struct pack_file *p = start(handle, 0);
    if (!p) return 0;
    p->limit = INT64_MAX;
    p->s.in  = p->buffer;
    p->error = fill(p);
    for (; *formats && !p->format; formats++)
        if (has_magic(p, *formats)) p->format = *formats;
    start_expand(p);
    return p;
}

struct pack_file *pack_reader_part(int handle, const struct pack_format *format,
                                   int64_t limit)
{
    struct pack_file *p = start(handle, format);
    if (!p) return 0;
    p->limit = limit;
    p->s.in  = p->buffer;
    start_expand(p);
    return p;
}

// Several packed files may follow each other. 1 = there is another one
static int next_member(struct pack_file *p)
{
    if (!p->format->magic) return 0;
    if (p->s.in_left < p->format->magic_size) p->error = fill(p);
    if (p->error || !has_magic(p, p->format)) return 0;
    p->format->expand_stop(&p->s);
    p->started = p->ended = 0;
    start_expand(p);
    return !p->error;
}

int64_t pack_read(struct pack_file *p, void *data, size_t n)
{
    p->s.out      = data;
    p->s.out_left = n;
    while (p->s.out_left > 0 && !p->error) {
        if (p->ended && !next_member(p)) break;
        if (p->s.in_left == 0 && !p->eof) p->error = fill(p);
        if (p->error) break;

        size_t in = p->s.in_left, out = p->s.out_left;
        if (!p->format) {
            size_t part = in < out ? in : out;
            if (part == 0) break;
            memcpy(p->s.out, p->s.in, part);
            p->s.in  += part;  p->s.in_left  -= part;
            p->s.out += part;  p->s.out_left -= part;
            continue;
        }
        int r = p->format->expand(&p->s, p->eof);
        if (r < 0)              p->error = r;
        else if (r == PACK_END) p->ended = 1;
        else if (in == p->s.in_left && out == p->s.out_left && p->eof)
            p->error = PACK_SHORT;
    }
    // What came out before an error is still delivered
    if (p->s.out_left < n) return n - p->s.out_left;
    return p->error;
}

const struct pack_format *pack_format_of(const struct pack_file *p)
{
    return p->format;
}

int64_t pack_bytes(const struct pack_file *p)
{
    return p->bytes;
}

int pack_finish(struct pack_file *p)
{
    int error = p->error;
    if (p->writing) {
        for (int r = PACK_OK; p->format && !error && r != PACK_END; ) {
            r = p->format->compress(&p->s, 1);
            if (r < 0) error = r;
            else if (p->s.out_left == 0) error = flush(p);
        }
        if (!error) error = flush(p);
        if (p->started) p->format->compress_stop(&p->s);
    } else if (p->started) {
        p->format->expand_stop(&p->s);
    }
    free(p);
    return error;
}
