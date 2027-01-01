// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// screen.h: the whole screen as an array, for programs that wrote directly to
// video memory (B800:0000) in DOS

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

#define SCREEN_WIDTH  80
#define SCREEN_HEIGHT 30

// Characters in the lower 8 bits, the color above: background * 16 +
// foreground. Changes only appear with screen_update()
extern uint16_t screen[SCREEN_HEIGHT][SCREEN_WIDTH];

void screen_update(void);           // print only what changed
void screen_text(int x, int y, int color, const char *s);   // put text into the array
void screen_cursor(int x, int y, int visible);
void screen_scroll(int top, int bottom, int color); // move lines top to bottom
                                                    // up
                                    // by one, with an empty one below
int  screen_read(uint16_t cells[SCREEN_HEIGHT][SCREEN_WIDTH]);  // get what is
                                    // visible now, also from other programs.
                                    // Cursor: row * 256 + column
void screen_leave(void);            // like screen_close(), but the screen
                                    // stays as it is
void screen_close(void);            // clear the screen, back to normal text.
                                    // screen_update() starts anew

#ifdef __cplusplus
}
#endif
