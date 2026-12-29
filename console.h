// Retro-DOS
// console.h: Textbildschirm mit 80 x 30 Zeichen in einem Framebuffer.
// Gehört zum BIOS, hängt aber nicht vom Pi-Modell ab

#pragma once
#include <stdint.h>
#include "image.h"

// fb = Framebuffer mit 640 x 480 Pixeln zu 32 Bit, stride = Pixel pro Zeile
void console_init(volatile uint32_t *fb, uint32_t stride);

// Zeichen ausgeben. Versteht \r, \n, \b und diese ANSI-Folgen:
//   ESC[...m                Farben: 0, 1, 5, 7, 22, 25, 27, 30-37, 39,
//                           40-47, 49, 90-97, 100-107
//   ESC[z;sH  ESC[z;sf      Cursor in Zeile z und Spalte s, ab 1
//   ESC[nA B C D            Cursor hoch, runter, rechts, links
//   ESC[nJ                  löschen: 0 = bis Ende, 1 = ab Anfang, 2 = alles
//   ESC[nK                  dasselbe für die Zeile
//   ESC[o;ur               nur die Zeilen o bis u rollen, ESC[r = alle
//   ESC[s  ESC[u            Position merken und zurückkehren
//   ESC[?25l  ESC[?25h      Cursor aus und an
void console_put(char c);

// Cursor zeigen oder wegnehmen, solange auf eine Taste gewartet wird
void console_cursor(int on);
int  console_column(void);      // 0 bis 79, 80 = Zeile ist voll

// Alle 80 x 30 Zellen kopieren: Zeichen in den unteren 8 Bits, darüber die
// Farbe. Liefert die Stelle des Cursors, Zeile * 256 + Spalte
int  console_read(uint16_t *cells);

// Grafik an: Der Framebuffer gehört dem Programm. Text kommt nur noch in den
// Textpuffer und erscheint, wenn die Grafik wieder aus ist
int  console_graphics(int on);  // liefert den alten Wert
void console_draw(const struct image *image);
