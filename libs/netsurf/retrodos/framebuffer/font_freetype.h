// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// font_freetype.h: takes the place of the header of NetSurf with this name. Our letters
// come from font.c, and plot.c passes them on. framebuffer.c still wants to have this
// function for its own version, which nobody calls

#pragma once

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H

static inline FT_Glyph fb_getglyph(const plot_font_style_t *style, uint32_t c)
{
    (void)style;
    (void)c;
    return 0;
}
