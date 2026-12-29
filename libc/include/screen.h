// Retro-DOS, C-Bibliothek
// screen.h: ganzer Bildschirm als Feld, für Programme, die unter DOS
// direkt in den Bildspeicher (B800:0000) geschrieben haben

#pragma once
#include <stdint.h>

#define SCREEN_WIDTH  80
#define SCREEN_HEIGHT 30

// Zeichen in den unteren 8 Bits, darüber die Farbe: Hintergrund * 16 +
// Vordergrund. Änderungen erscheinen erst mit screen_update()
extern uint16_t screen[SCREEN_HEIGHT][SCREEN_WIDTH];

void screen_update(void);           // nur Geändertes ausgeben
void screen_cursor(int x, int y, int visible);
void screen_scroll(int top, int bottom, int color); // Zeilen top bis bottom um
                                    // eine nach oben, unten eine leere
void screen_close(void);            // Bildschirm leeren, zurück zu normalem
                                    // Text. screen_update() beginnt neu
