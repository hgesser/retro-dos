// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// image.h: images from a program for the graphics screen. There are two kinds of it:
// 640 x 480 pixels with up to 256 colors, and all pixels of the monitor in true color

#pragma once
#include <stdint.h>

// 640 x 480 pixels, function 101h
struct image {
    const uint8_t  *pixels;         // one byte per pixel, number of the color
    const uint32_t *palette;        // colors as 0x00RRGGBB
    uint32_t stride;                // bytes from one line to the next
    uint32_t x, y;                  // target on the screen
    uint32_t width, height;         // size in pixels of the image
    uint32_t scale_x, scale_y;      // each of them becomes this wide and high
};

// The large screen. Function 11Dh: x0 = pointer, turn it on. Before, width and height
// are the largest size that the program wants, 0 = no matter. Afterwards they are what
// it gets. It is the size of the monitor divided by a whole number, so that all pixels
// are sharp. ERR_NOT_FOUND = no monitor
struct screen_size {
    uint32_t width, height;
};

// Function 11Eh: x0 = pointer, draw on the large screen. What does not fit is cut off
struct picture {
    const uint32_t *pixels;         // 0x00RRGGBB
    uint32_t stride;                // pixels from one line to the next
    uint32_t x, y;                  // target on the screen
    uint32_t width, height;
};
