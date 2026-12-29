/* Retro-DOS, siehe README.md. SPDX-License-Identifier: MPL-2.0
 * retrodos.h: Bildschirmfunktionen von DJGPP, die scr.c benutzt */
#ifndef NCN_RETRODOS_H
#define NCN_RETRODOS_H

#include <screen.h>

#define _NORMALCURSOR 1
#define _NOCURSOR 0

#define ScreenRows() SCREEN_HEIGHT
#define ScreenCols() SCREEN_WIDTH
#define _set_screen_lines(lines) ((void) (lines))

void ScreenUpdate (const unsigned short *cells);
void ScreenRetrieve (unsigned short *cells);
void ScreenClear (void);
void ScreenPutChar (int ch, int attr, int x, int y);
void ScreenSetCursor (int row, int col);
void ScreenGetCursor (int *row, int *col);
void _setcursortype (int type);

void _fixpath (const char *in, char *out);      /* vollständiger Pfad */

#endif
