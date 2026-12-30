// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// cp437.h: convert characters between CP437 and Unicode

#pragma once
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

uint32_t cp437_to_unicode(uint8_t c);
// Symbol the screen draws for c, also for control characters
uint32_t cp437_glyph(uint8_t c);
uint8_t  cp437_from_unicode(uint32_t u);    // 0 = not in CP437

#ifdef __cplusplus
}
#endif
