// Retro-DOS, C-Bibliothek
// video.h: Grafikbildschirm mit 640 x 480 Pixeln

#pragma once
#include "image.h"

// 1 = Grafik an, der Bildschirm wird schwarz. 0 = zurück zum Text. Text
// erscheint währenddessen nur an der seriellen Schnittstelle. Am Ende des
// Programms schaltet Retro-DOS selbst zurück
void video_graphics(int on);
void video_draw(const struct image *image);
