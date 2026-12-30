// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// symbol.h: characters with an image of their own on the serial port

#pragma once
#include <stdint.h>

#define GLYPH_SIZE 16           // bytes of an image, 8 pixels each

// Unicode character that looks most like the image a program has defined for c.
// font = the 256 usual images
uint32_t symbol_similar(uint8_t c, const uint8_t *glyph, const uint8_t *font);
