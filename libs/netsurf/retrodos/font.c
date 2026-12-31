// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// font.c: measures and draws text for NetSurf. FreeType turns the outlines of the letters
// in \dos\netsurf\fonts into pixels
//
// The width of a letter is not rounded, so a line keeps its look in every size. A letter
// can begin at every quarter of a pixel. In height, FreeType fits it to the pixels

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_OUTLINE_H

#include "libnsfb.h"
#include "libnsfb_plot.h"

#include "utils/errors.h"
#include "utils/nsoption.h"
#include "utils/utf8.h"
#include "netsurf/browser.h"
#include "netsurf/layout.h"
#include "netsurf/plot_style.h"
#include "netsurf/plotters.h"
#include "netsurf/utf8.h"
#include "framebuffer/font.h"
#include "drawing.h"

#define FONT_DIR   "/netsurf/fonts/"
#define PAGES      512                  // characters up to 1FFFFh, 256 in every page
#define LETTERS    8192                 // table of finished letters, a power of 2
#define CACHE_SIZE (8 << 20)            // bytes they may need
#define MAX_SIZE   (1000 * 64)          // in 1/64 pixels
#define SLANT      0x3400               // about 11 degrees, 10000h = 45

// ---- Fonts ----

struct character {
    uint16_t glyph;                     // number in the font
    uint8_t  font;                      // where it is, if the right one does not have it
    bool     known;
    float    width;                     // for size 1
};

enum { SANS, SANS_BOLD, SANS_ITALIC, SANS_BOLD_ITALIC, SERIF, SERIF_BOLD, MONO, MONO_BOLD,
       FONTS };

static struct font {
    const char       *name;
    FT_Face           face;
    uint8_t          *data;
    bool              tried;
    int               size;             // the one that is set in face
    struct character *pages[PAGES];
} fonts[FONTS] = {
    { .name = "DejaVuSans.ttf" },         { .name = "DejaVuSans-Bold.ttf" },
    { .name = "DejaVuSans-Oblique.ttf" }, { .name = "DejaVuSans-BoldOblique.ttf" },
    { .name = "DejaVuSerif.ttf" },        { .name = "DejaVuSerif-Bold.ttf" },
    { .name = "DejaVuSansMono.ttf" },     { .name = "DejaVuSansMono-Bold.ttf" },
};

static FT_Library library;

static const char *setting(int font)
{
    switch (font) {
        case SANS:             return nsoption_charp(fb_face_sans_serif);
        case SANS_BOLD:        return nsoption_charp(fb_face_sans_serif_bold);
        case SANS_ITALIC:      return nsoption_charp(fb_face_sans_serif_italic);
        case SANS_BOLD_ITALIC: return nsoption_charp(fb_face_sans_serif_italic_bold);
        case SERIF:            return nsoption_charp(fb_face_serif);
        case SERIF_BOLD:       return nsoption_charp(fb_face_serif_bold);
        case MONO:             return nsoption_charp(fb_face_monospace);
        default:               return nsoption_charp(fb_face_monospace_bold);
    }
}

static bool open_font(struct font *f, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    rewind(file);
    f->data = size > 0 ? malloc(size) : 0;
    if (f->data && fread(f->data, 1, size, file) == (size_t)size
        && FT_New_Memory_Face(library, f->data, size, 0, &f->face) == 0) {
        if (FT_IS_SCALABLE(f->face) && f->face->units_per_EM
            && FT_Select_Charmap(f->face, FT_ENCODING_UNICODE) == 0) {
            fclose(file);
            return true;
        }
        FT_Done_Face(f->face);
    }
    fclose(file);
    f->face = 0;
    free(f->data);
    f->data = 0;
    return false;
}

// The files are only read when a page needs them. 0 = there is no such font
static struct font *get_font(int number)
{
    struct font *f = &fonts[number];
    if (!f->tried) {
        const char *own = setting(number);
        char path[100];
        f->tried = true;
        snprintf(path, sizeof path, FONT_DIR "%s", f->name);
        if (!own || !*own || !open_font(f, own)) open_font(f, path);
    }
    return f->face ? f : 0;
}

// Which font has this character, and how wide is it?
static struct character find_character(int font, uint32_t c)
{
    // Look into the usual font for those that others do not have
    int order[] = { font, font == SANS_BOLD || font == SERIF_BOLD || font == MONO_BOLD
                          || font == SANS_BOLD_ITALIC ? SANS_BOLD : SANS, SANS };
    struct character result = { 0, SANS, true, 0 };
    for (int i = 0; i < 3; i++) {
        struct font *f = get_font(order[i]);
        if (!f) continue;
        FT_UInt glyph = FT_Get_Char_Index(f->face, c);
        if (!glyph && i < 2) continue;  // the last one draws a box instead
        if (FT_Load_Glyph(f->face, glyph, FT_LOAD_NO_SCALE) != 0) continue;
        result.glyph = glyph;
        result.font = order[i];
        result.width = (float)f->face->glyph->advance.x / f->face->units_per_EM;
        break;
    }
    return result;
}

static struct character get_character(int font, uint32_t c)
{
    if (c >> 8 >= PAGES) c = 0xFFFD;
    struct character **page = &fonts[font].pages[c >> 8];
    if (!*page && !(*page = calloc(256, sizeof **page))) return find_character(font, c);
    struct character *entry = &(*page)[c & 0xFF];
    if (!entry->known) *entry = find_character(font, c);
    return *entry;
}

// Control characters, and those that only say how to arrange others
static bool is_invisible(uint32_t c)
{
    return c < 0x20 || (c >= 0x7F && c < 0xA0) || c == 0xAD || (c >= 0x200B && c <= 0x200F)
           || (c >= 0x2028 && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F)
           || (c >= 0xFE00 && c <= 0xFE0F) || c == 0xFEFF;
}

// ---- Styles ----

struct style {
    int   font;
    int   size;                         // in 1/64 pixels
    float pixels;                       // the same as a number of pixels
    bool  slant;                        // there is no italic font, so lean the letters
};

static struct style get_style(const plot_font_style_t *s)
{
    bool bold = s->weight >= 600, italic = s->flags & (FONTF_ITALIC | FONTF_OBLIQUE);
    struct style result = { SANS, 0, 0, false };
    if (s->family == PLOT_FONT_FAMILY_SERIF)          result.font = SERIF + bold;
    else if (s->family == PLOT_FONT_FAMILY_MONOSPACE) result.font = MONO + bold;
    else                                              result.font = SANS + bold + 2 * italic;
    result.slant = italic && result.font >= SERIF;
    float size = (float)s->size / PLOT_STYLE_SCALE * browser_get_dpi() / 72 * 64;
    result.size = size < 64 ? 64 : size > MAX_SIZE ? MAX_SIZE : (int)roundf(size);
    result.pixels = result.size / 64.0f;
    return result;
}

static uint32_t next_character(const char *s, size_t length, size_t *at)
{
    // The address bar of NetSurf has umlauts in Latin-1, see main.c
    const unsigned char *p = (const unsigned char *)s + *at;
    size_t more = *p < 0x80 ? 0 : *p >= 0xF0 ? 3 : *p >= 0xE0 ? 2 : *p >= 0xC0 ? 1 : length;
    for (size_t i = 1; i <= more; i++) {
        if (more < length - *at && (p[i] & 0xC0) == 0x80) continue;
        ++*at;
        return *p;
    }
    uint32_t c = utf8_to_ucs4(s + *at, length - *at);
    size_t next = utf8_next(s, length, *at);
    *at = next > *at ? next : *at + 1;
    return c;
}

static float character_width(const struct style *s, uint32_t c)
{
    return is_invisible(c) ? 0 : get_character(s->font, c).width * s->pixels;
}

// ---- Finished letters ----

struct letter {
    uint64_t key;                       // 0 = this place is free
    int16_t  left, top;                 // from the start on the baseline
    uint16_t width, height;
    uint8_t *pixels;                    // 0 to 255 each, 0 = nothing to see
};

static struct letter *letters;
static size_t         letter_count, letter_bytes;

static void forget_letters(void)
{
    for (size_t i = 0; letters && i < LETTERS; i++) free(letters[i].pixels);
    if (letters) memset(letters, 0, LETTERS * sizeof *letters);
    letter_count = letter_bytes = 0;
}

static void render(struct letter *l, const struct character *c, const struct style *s,
                   int quarter)
{
    struct font *f = get_font(c->font);
    if (!f) return;
    if (f->size != s->size) {
        if (FT_Set_Char_Size(f->face, 0, s->size, 72, 72) != 0) return;
        f->size = s->size;
    }
    if (FT_Load_Glyph(f->face, c->glyph, FT_LOAD_TARGET_LIGHT | FT_LOAD_FORCE_AUTOHINT
                                         | FT_LOAD_NO_BITMAP) != 0)
        return;
    FT_GlyphSlot slot = f->face->glyph;
    if (slot->format != FT_GLYPH_FORMAT_OUTLINE) return;
    if (s->slant) {
        FT_Matrix lean = { 0x10000, SLANT, 0, 0x10000 };
        FT_Outline_Transform(&slot->outline, &lean);
    }
    FT_Outline_Translate(&slot->outline, quarter * 16, 0);
    if (FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL) != 0) return;
    const FT_Bitmap *b = &slot->bitmap;
    size_t size = (size_t)b->width * b->rows;
    if (!size || !(l->pixels = malloc(size))) return;
    for (unsigned y = 0; y < b->rows; y++)
        memcpy(l->pixels + (size_t)y * b->width, b->buffer + (ptrdiff_t)y * b->pitch, b->width);
    l->left = slot->bitmap_left;
    l->top = slot->bitmap_top;
    l->width = b->width;
    l->height = b->rows;
    letter_bytes += size;
}

// Valid until the next call
static const struct letter *get_letter(const struct character *c, const struct style *s,
                                       int quarter)
{
    if (!letters && !(letters = calloc(LETTERS, sizeof *letters))) return 0;
    if (letter_count > LETTERS * 3 / 4 || letter_bytes > CACHE_SIZE) forget_letters();
    uint64_t key = 1 | quarter << 1 | s->slant << 3 | c->font << 4 | (uint64_t)c->glyph << 8
                   | (uint64_t)s->size << 24;
    size_t i = (key * 0x9E3779B97F4A7C15u) >> 40;
    for (;; i++) {
        struct letter *l = &letters[i % LETTERS];
        if (l->key == key) return l;
        if (l->key) continue;
        l->key = key;
        letter_count++;
        render(l, c, s, quarter);
        return l;
    }
}

nserror draw_text(const struct redraw_context *ctx, const struct plot_font_style *style,
                  int x, int y, const char *text, size_t length)
{
    (void)ctx;
    nsfb_t *surface = drawing_surface();
    struct style s = get_style(style);
    float pen = 0;
    nsfb_bbox_t clip;
    if (!surface || !nsfb_plot_get_clip(surface, &clip)) return NSERROR_OK;
    for (size_t at = 0; at < length; ) {
        uint32_t c = next_character(text, length, &at);
        if (is_invisible(c)) continue;
        struct character letter = get_character(s.font, c);
        int quarters = (int)floorf(pen * 4 + 0.5f);
        int left = x + (quarters >> 2);
        if (left - s.size / 64 > clip.x1) break;
        const struct letter *l = get_letter(&letter, &s, quarters & 3);
        if (l && l->pixels) {
            int x0 = left + l->left, y0 = y - l->top;
            nsfb_bbox_t box = { x0, y0, x0 + l->width, y0 + l->height };
            nsfb_plot_glyph8(surface, &box, l->pixels, l->width, style->foreground);
        }
        pen += letter.width * s.pixels;
    }
    return NSERROR_OK;
}

// ---- Measuring ----

nserror fb_font_width(const plot_font_style_t *style, const char *text, size_t length,
                      int *width)
{
    struct style s = get_style(style);
    float x = 0;
    for (size_t at = 0; at < length; ) x += character_width(&s, next_character(text, length, &at));
    *width = (int)roundf(x);
    return NSERROR_OK;
}

// Between which characters is x?
nserror fb_font_position(const plot_font_style_t *style, const char *text, size_t length,
                         int x, size_t *offset, int *actual_x)
{
    struct style s = get_style(style);
    float before = 0;
    size_t at = 0;
    while (at < length) {
        size_t next = at;
        float after = before + character_width(&s, next_character(text, length, &next));
        if (after > x) {
            if (after - x < x - before) {
                before = after;
                at = next;
            }
            break;
        }
        before = after;
        at = next;
    }
    *offset = at;
    *actual_x = (int)roundf(before);
    return NSERROR_OK;
}

// Where can the line end if there is only room for x pixels? At the last space before, or
// if there is none, at the first one after it, or at the end
static nserror split(const plot_font_style_t *style, const char *text, size_t length, int x,
                     size_t *offset, int *actual_x)
{
    struct style s = get_style(style);
    float now = 0, space_x = 0;
    size_t space = 0;
    for (size_t at = 0; at < length; ) {
        size_t start = at;
        uint32_t c = next_character(text, length, &at);
        if (c == ' ') {
            space = start;
            space_x = now;
        }
        now += character_width(&s, c);
        if (now > x && space) {
            *offset = space;
            *actual_x = (int)roundf(space_x);
            return NSERROR_OK;
        }
    }
    *offset = length;
    *actual_x = (int)roundf(now);
    return NSERROR_OK;
}

static struct gui_layout_table layout = {
    .width = fb_font_width,
    .position = fb_font_position,
    .split = split,
};

struct gui_layout_table *framebuffer_layout_table = &layout;
struct gui_utf8_table   *framebuffer_utf8_table;        // 0 = the usual one

// ---- Start and end ----

bool fb_font_init(void)
{
    return FT_Init_FreeType(&library) == 0 && get_font(SANS);
}

bool fb_font_finalise(void)
{
    forget_letters();
    free(letters);
    letters = 0;
    for (int i = 0; i < FONTS; i++) {
        struct font *f = &fonts[i];
        if (f->face) FT_Done_Face(f->face);
        free(f->data);
        for (int n = 0; n < PAGES; n++) free(f->pages[n]);
        *f = (struct font){ .name = f->name };
    }
    FT_Done_FreeType(library);
    return true;
}
