// Retro-DOS
// cp437.h: Zeichen zwischen CP437 und Unicode umwandeln

#pragma once
#include <stdint.h>

uint32_t cp437_to_unicode(uint8_t c);
// Symbol, das der Bildschirm für c zeichnet, auch für Steuerzeichen
uint32_t cp437_glyph(uint8_t c);
uint8_t  cp437_from_unicode(uint32_t u);    // 0 = gibt es in CP437 nicht
