// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// symbol.c: characters with an image of their own on the serial port
//
// A program may give characters new images, for example for windows with thin
// borders. Our screen shows them, a terminal cannot. It gets the character that
// differs in the fewest pixels.

#include "cp437.h"
#include "symbol.h"

#define MAX_DIFFERENCE 28       // of 128 pixels, otherwise nothing is similar
#define MARGIN         16       // so much better than the usual one

// Lines at the edge of the cell, which CP437 does not have
static const struct {
    uint16_t unicode;
    uint8_t  top, middle, bottom;       // pixels of the first line, the last one
    uint8_t  height;                    // and those between, lines at the edges
} edges[] = {
    { 0x258F, 0xC0, 0xC0, 0xC0, 1 },    // left
    { 0x2595, 0x01, 0x01, 0x01, 1 },    // right
    { 0x2594, 0xFF, 0x00, 0x00, 2 },    // top
    { 0x2581, 0x00, 0x00, 0xFF, 2 },    // bottom
    { '[',    0xFF, 0x80, 0xFF, 1 },    // left half of a box
    { ']',    0xFF, 0x01, 0xFF, 1 },
};

static int bits(uint8_t b)
{
    int n = 0;
    for (; b; b &= b - 1) n++;
    return n;
}

static int difference(const uint8_t *a, const uint8_t *b)
{
    int n = 0;
    for (int i = 0; i < GLYPH_SIZE; i++) n += bits(a[i] ^ b[i]);
    return n;
}

uint32_t symbol_similar(uint8_t c, const uint8_t *glyph, const uint8_t *font)
{
    // The usual one remains unless another one is clearly better: letters in a
    // different font are still letters
    int usual = difference(glyph, &font[c * GLYPH_SIZE]);
    int least = usual - MARGIN;
    if (least > MAX_DIFFERENCE) least = MAX_DIFFERENCE;
    uint32_t best = cp437_glyph(c);

    for (unsigned i = 0; i < sizeof edges / sizeof edges[0]; i++) {
        uint8_t image[GLYPH_SIZE];
        for (int y = 0; y < GLYPH_SIZE; y++)
            image[y] = y < edges[i].height ? edges[i].top
                       : y >= GLYPH_SIZE - edges[i].height ? edges[i].bottom
                                                           : edges[i].middle;
        int d = difference(glyph, image);
        if (d < least) {
            least = d;
            best  = edges[i].unicode;
        }
    }
    for (int i = 0; i < 256; i++) {
        // Only symbols, lines and blocks, and the space
        if ((i > 0x20 && i < 0xB0) || (i > 0xDF && i < 0xF9) || i == 0xFF) continue;
        int d = difference(glyph, &font[i * GLYPH_SIZE]);
        if (d < least) {
            least = d;
            best  = cp437_glyph(i);
        }
    }
    return best;
}
