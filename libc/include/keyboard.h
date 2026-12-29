// Retro-DOS, C-Bibliothek
// keyboard.h: Tasten wie vom PC-BIOS (int 16h). Unten der ASCII-Code,
// 0 bei Sondertasten, in den Bits 8 bis 15 der Scancode

#pragma once

#define KEY_SHIFT 0x03
#define KEY_CTRL  0x04
#define KEY_ALT   0x08

int      key_ready(void);           // liegt eine Taste bereit?
unsigned key_read(void);            // auf eine Taste warten
int      key_break(void);           // wurde Strg-C gedrückt? Andere Tasten
                                    // bleiben liegen
int      key_shift(void);           // Umschalttasten der bereitliegenden
                                    // Taste, 0 = keine Taste. Strg-C kommt
                                    // als Taste, statt das Programm zu beenden
