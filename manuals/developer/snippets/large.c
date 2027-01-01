// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// large.c: all pixels of the monitor in true color

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <keyboard.h>
#include <video.h>

int main(void)
{
    struct screen_size size = { 0, 0 };         // 0 = as large as possible
    if (video_large(&size) != 0) {
        puts("There is no monitor");
        return 1;
    }
    uint32_t *pixels = malloc(size.width * size.height * sizeof *pixels);
    if (!pixels) return 1;
    for (uint32_t y = 0; y < size.height; y++)
        for (uint32_t x = 0; x < size.width; x++)
            pixels[y * size.width + x] = (x * 255 / size.width) << 16 | y * 255 / size.height;

    struct picture picture = { .pixels = pixels, .stride = size.width,
                               .width = size.width, .height = size.height };
    video_picture(&picture);
    key_read();
    video_graphics(0);
    printf("%u x %u pixels\n", size.width, size.height);
    return 0;
}
