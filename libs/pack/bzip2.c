// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bzip2.c: the bzip2 method with libbzip2

#include <bzlib.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include "pack.h"

// libbzip2 calls this when it no longer understands itself
void bz_internal_error(int code)
{
    fprintf(stderr, _("bzip2: internal error %d\n"), code);
    exit(3);
}

static int result(int r)
{
    switch (r) {
        case BZ_OK:
        case BZ_RUN_OK:
        case BZ_FINISH_OK:  return PACK_OK;
        case BZ_STREAM_END: return PACK_END;
        case BZ_MEM_ERROR:  return PACK_MEMORY;
        default:            return PACK_DAMAGED;
    }
}

static void before(struct pack_stream *s, bz_stream *b)
{
    b->next_in   = (char *)s->in;
    b->avail_in  = s->in_left;
    b->next_out  = (char *)s->out;
    b->avail_out = s->out_left;
}

static int after(struct pack_stream *s, bz_stream *b, int r)
{
    s->in       = (const uint8_t *)b->next_in;
    s->in_left  = b->avail_in;
    s->out      = (uint8_t *)b->next_out;
    s->out_left = b->avail_out;
    return result(r);
}

static int compress_start(struct pack_stream *s, const struct pack_info *i)
{
    bz_stream *b = s->state = calloc(1, sizeof *b);
    if (!b) return PACK_MEMORY;
    // The level is the size of a block in 100 KB. More than there is data only
    // costs memory
    int level = i->level ? i->level : 9;
    if (i->size > 0 && i->size < (level - 1) * 100000L)
        level = i->size / 100000 + 1;
    int r = BZ2_bzCompressInit(b, level, 0, 0);
    if (r != BZ_OK) free(b);
    return result(r);
}

static int compress_step(struct pack_stream *s, int finish)
{
    before(s, s->state);
    return after(s, s->state, BZ2_bzCompress(s->state,
                                             finish ? BZ_FINISH : BZ_RUN));
}

static void compress_stop(struct pack_stream *s)
{
    BZ2_bzCompressEnd(s->state);
    free(s->state);
}

static int expand_start(struct pack_stream *s)
{
    bz_stream *b = s->state = calloc(1, sizeof *b);
    if (!b) return PACK_MEMORY;
    int r = BZ2_bzDecompressInit(b, 0, 0);
    if (r != BZ_OK) free(b);
    return result(r);
}

static int expand_step(struct pack_stream *s, int finish)
{
    (void)finish;
    before(s, s->state);
    return after(s, s->state, BZ2_bzDecompress(s->state));
}

static void expand_stop(struct pack_stream *s)
{
    BZ2_bzDecompressEnd(s->state);
    free(s->state);
}

const struct pack_format pack_bzip2 = {
    .name = "bzip2", .suffix = ".bz2", .tar_suffix = ".tbz",
    .magic = "BZh", .magic_size = 3, .level = 9,
    .compress_start = compress_start, .compress = compress_step,
    .compress_stop = compress_stop,
    .expand_start = expand_start, .expand = expand_step,
    .expand_stop = expand_stop,
};
