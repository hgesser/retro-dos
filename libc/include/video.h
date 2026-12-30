// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// video.h: graphics screen with 640 x 480 pixels

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include "image.h"

// 1 = graphics on, the screen turns black. 0 = back to text. Meanwhile text
// only appears on the serial port. At the end of the program Retro-DOS switches
// back by itself
void video_graphics(int on);
void video_draw(const struct image *image);

#ifdef __cplusplus
}
#endif
