// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pager.h: shows a text on the whole screen, for man and less

#pragma once
#include <stdint.h>

// A cell is a character with these bits
#define PAGER_BOLD      0x100
#define PAGER_UNDERLINE 0x200

// Fill the text: characters one after the other, then the end of the line. Lines that
// are too long for the screen continue in the next one. 0 = not enough memory
int pager_put(uint16_t cell);
int pager_end_line(void);

// Show the text until the user quits. name is for the last line. For a manual page
// (manual = 1) headings and the lines at the edge have their own colors. Keys come from
// handle 0, which must be the keyboard
void pager_view(const char *name, int manual);

// Print the text without colors, if the output goes to a file or a pipe
void pager_print(void);
