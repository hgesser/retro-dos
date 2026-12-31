// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// video.c: graphics screen

#include "internal.h"
#include "video.h"

void video_graphics(int on)                 { bdos_call(0x100, on); }
void video_draw(const struct image *image)  { bdos_call(0x101, (uint64_t)image); }

int  video_large(struct screen_size *size)  { return bdos_call(0x11D, (uint64_t)size); }
void video_picture(const struct picture *p) { bdos_call(0x11E, (uint64_t)p); }

int mouse_read(struct mouse_event *event)   { return bdos_call(0x11F, (uint64_t)event); }
