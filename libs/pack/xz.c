// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// xz.c: the LZMA2 method with liblzma from XZ Utils

#include <lzma.h>
#include <stdlib.h>
#include "pack.h"

static int result(lzma_ret r)
{
    switch (r) {
        case LZMA_OK:
        case LZMA_BUF_ERROR:         return PACK_OK;
        case LZMA_STREAM_END:        return PACK_END;
        case LZMA_MEM_ERROR:
        case LZMA_MEMLIMIT_ERROR:    return PACK_MEMORY;
        case LZMA_OPTIONS_ERROR:
        case LZMA_UNSUPPORTED_CHECK: return PACK_UNKNOWN;
        default:                     return PACK_DAMAGED;
    }
}

static int step(struct pack_stream *s, int finish)
{
    lzma_stream *z = s->state;
    z->next_in   = s->in;
    z->avail_in  = s->in_left;
    z->next_out  = s->out;
    z->avail_out = s->out_left;
    lzma_ret r = lzma_code(z, finish ? LZMA_FINISH : LZMA_RUN);
    s->in       = z->next_in;
    s->in_left  = z->avail_in;
    s->out      = z->next_out;
    s->out_left = z->avail_out;
    return result(r);
}

static void stop(struct pack_stream *s)
{
    lzma_end(s->state);
    free(s->state);
}

static int compress_start(struct pack_stream *s, const struct pack_info *i)
{
    lzma_options_lzma options;
    lzma_filter filters[] = {
        { LZMA_FILTER_LZMA2, &options }, { LZMA_VLI_UNKNOWN, 0 }
    };
    if (lzma_lzma_preset(&options, i->level ? (uint32_t)i->level
                                              : LZMA_PRESET_DEFAULT))
        return PACK_UNKNOWN;
    // How far xz looks back determines the memory: ten times as much. Going
    // further than the start of the file is unnecessary
    if (i->size > 0 && i->size < options.dict_size)
        options.dict_size = i->size;
    if (options.dict_size < LZMA_DICT_SIZE_MIN)
        options.dict_size = LZMA_DICT_SIZE_MIN;

    lzma_stream *z = s->state = calloc(1, sizeof *z);
    if (!z) return PACK_MEMORY;
    int r = result(lzma_stream_encoder(z, filters, LZMA_CHECK_CRC64));
    if (r != PACK_OK) stop(s);
    return r;
}

static int expand_start(struct pack_stream *s)
{
    lzma_stream *z = s->state = calloc(1, sizeof *z);
    if (!z) return PACK_MEMORY;
    int r = result(lzma_stream_decoder(z, UINT64_MAX, LZMA_CONCATENATED));
    if (r != PACK_OK) stop(s);
    return r;
}

const struct pack_format pack_xz = {
    .name = "xz", .suffix = ".xz", .tar_suffix = ".txz",
    .magic = "\xFD" "7zXZ\0", .magic_size = 6, .level = 6,
    .compress_start = compress_start, .compress = step, .compress_stop = stop,
    .expand_start = expand_start, .expand = step, .expand_stop = stop,
};
