// Retro-DOS
// image.h: Bild aus einem Programm für den Grafikbildschirm. Der hat
// 640 x 480 Pixel

#pragma once
#include <stdint.h>

struct image {
    const uint8_t  *pixels;         // ein Byte pro Pixel, Nummer der Farbe
    const uint32_t *palette;        // Farben als 0x00RRGGBB
    uint32_t stride;                // Bytes von einer Zeile zur nächsten
    uint32_t x, y;                  // Ziel auf dem Bildschirm
    uint32_t width, height;         // Größe in Pixeln des Bildes
    uint32_t scale_x, scale_y;      // jeder davon wird so breit und so hoch
};
