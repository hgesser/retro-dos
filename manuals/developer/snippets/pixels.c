// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// pixels.c: 640 x 480 pixels with 256 colors

#include <stdint.h>
#include <keyboard.h>
#include <video.h>

static uint8_t pixels[480][640];
static uint32_t palette[256];

int main(void)
{
    for (int i = 0; i < 256; i++) palette[i] = i << 16 | (255 - i) << 8 | 128;
    for (int y = 0; y < 480; y++)
        for (int x = 0; x < 640; x++) pixels[y][x] = (x * x + y * y) >> 9;

    struct image image = { .pixels = pixels[0], .palette = palette, .stride = 640,
                           .width = 640, .height = 480, .scale_x = 1, .scale_y = 1 };
    video_graphics(1);
    video_draw(&image);
    key_read();
    video_graphics(0);
    return 0;
}
