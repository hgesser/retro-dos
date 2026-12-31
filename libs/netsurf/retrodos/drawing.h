// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// drawing.h: what plot.c and font.c agree on

#pragma once

#include <stddef.h>
#include "utils/errors.h"

struct nsfb_s;
struct plot_font_style;
struct redraw_context;

// The screen NetSurf draws on, 0 = none
struct nsfb_s *drawing_surface(void);

nserror draw_text(const struct redraw_context *ctx, const struct plot_font_style *style,
                  int x, int y, const char *text, size_t length);
