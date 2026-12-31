// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// video.h: graphics screen and mouse

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include "devices.h"
#include "image.h"

// 1 = graphics with 640 x 480 pixels on, the screen turns black. 0 = back to text. Meanwhile text
// only appears on the serial port. At the end of the program Retro-DOS switches
// back by itself
void video_graphics(int on);
void video_draw(const struct image *image);

// The large screen in true color, see image.h. video_graphics(0) leaves it, too. If the
// program starts another one, it has to draw everything again afterwards. Returns 0 if
// it worked
int  video_large(struct screen_size *size);
void video_picture(const struct picture *picture);

// What has the mouse done? See devices.h. The program draws the pointer itself
int  mouse_read(struct mouse_event *event);

#ifdef __cplusplus
}
#endif
