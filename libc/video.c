// Retro-DOS, C-Bibliothek
// video.c: Grafikbildschirm

#include "internal.h"
#include "video.h"

void video_graphics(int on)                 { bdos_call(0x100, on); }
void video_draw(const struct image *image)  { bdos_call(0x101, (uint64_t)image); }
