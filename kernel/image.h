// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// image.h: image from a program for the graphics screen, which has 640 x 480
// pixels

#pragma once
#include <stdint.h>

struct image {
    const uint8_t  *pixels;         // one byte per pixel, number of the color
    const uint32_t *palette;        // colors as 0x00RRGGBB
    uint32_t stride;                // bytes from one line to the next
    uint32_t x, y;                  // target on the screen
    uint32_t width, height;         // size in pixels of the image
    uint32_t scale_x, scale_y;      // each of them becomes this wide and high
};
