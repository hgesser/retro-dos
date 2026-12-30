// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// gzip.c: the "deflate" method with zlib, for gzip files and for ZIP

#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "pack.h"

// Number of bits of the window. zlib also takes the wrapper from this value
#define WINDOW_GZIP (15 + 16)
#define WINDOW_RAW  (-15)

struct state {
    z_stream  z;
    gz_header header;
    char      name[256];
};

static int result(int r)
{
    switch (r) {
        case Z_OK:
        case Z_BUF_ERROR:  return PACK_OK;      // just needs more room
        case Z_STREAM_END: return PACK_END;
        case Z_MEM_ERROR:  return PACK_MEMORY;
        default:           return PACK_DAMAGED;
    }
}

static int step(struct pack_stream *s, int (*run)(z_streamp, int), int flush)
{
    struct state *t = s->state;
    t->z.next_in   = (z_const Bytef *)s->in;
    t->z.avail_in  = s->in_left;
    t->z.next_out  = s->out;
    t->z.avail_out = s->out_left;
    int r = run(&t->z, flush);
    s->in       = t->z.next_in;
    s->in_left  = t->z.avail_in;
    s->out      = t->z.next_out;
    s->out_left = t->z.avail_out;
    return result(r);
}

static int start_deflate(struct pack_stream *s, const struct pack_info *i,
                         int window)
{
    struct state *t = s->state = calloc(1, sizeof *t);
    if (!t) return PACK_MEMORY;
    int r = deflateInit2(&t->z, i->level ? i->level : Z_DEFAULT_COMPRESSION,
                         Z_DEFLATED, window, 8, Z_DEFAULT_STRATEGY);
    if (r != Z_OK) {
        free(t);
        return result(r);
    }
    if (window == WINDOW_GZIP) {
        // The header uses a different character set, so we leave out names with
        // umlauts
        const char *c = i->name ? i->name : "";
        int plain = *c && strlen(c) < sizeof t->name;
        for (; *c; c++) if (*c & 0x80) plain = 0;
        if (plain) {
            strcpy(t->name, i->name);
            t->header.name = (Bytef *)t->name;
        }
        t->header.time = i->time;
        t->header.os   = 0;                     // FAT
        deflateSetHeader(&t->z, &t->header);
    }
    return PACK_OK;
}

static int gzip_start(struct pack_stream *s, const struct pack_info *i)
{
    return start_deflate(s, i, WINDOW_GZIP);
}

static int raw_start(struct pack_stream *s, const struct pack_info *i)
{
    return start_deflate(s, i, WINDOW_RAW);
}

static int compress_step(struct pack_stream *s, int finish)
{
    return step(s, deflate, finish ? Z_FINISH : Z_NO_FLUSH);
}

static void compress_stop(struct pack_stream *s)
{
    deflateEnd(&((struct state *)s->state)->z);
    free(s->state);
}

static int start_inflate(struct pack_stream *s, int window)
{
    struct state *t = s->state = calloc(1, sizeof *t);
    if (!t) return PACK_MEMORY;
    int r = inflateInit2(&t->z, window);
    if (r != Z_OK) free(t);
    return result(r);
}

static int gzip_expand_start(struct pack_stream *s)
{
    return start_inflate(s, WINDOW_GZIP);
}

static int raw_expand_start(struct pack_stream *s)
{
    return start_inflate(s, WINDOW_RAW);
}

static int expand_step(struct pack_stream *s, int finish)
{
    (void)finish;
    return step(s, inflate, Z_NO_FLUSH);
}

static void expand_stop(struct pack_stream *s)
{
    inflateEnd(&((struct state *)s->state)->z);
    free(s->state);
}

const struct pack_format pack_gzip = {
    .name = "gzip", .suffix = ".gz", .tar_suffix = ".tgz",
    .magic = "\x1f\x8b", .magic_size = 2, .level = 6,
    .compress_start = gzip_start, .compress = compress_step,
    .compress_stop = compress_stop,
    .expand_start = gzip_expand_start, .expand = expand_step,
    .expand_stop = expand_stop,
};

const struct pack_format pack_deflate = {
    .name = "deflate", .level = 6,
    .compress_start = raw_start, .compress = compress_step,
    .compress_stop = compress_stop,
    .expand_start = raw_expand_start, .expand = expand_step,
    .expand_stop = expand_stop,
};
