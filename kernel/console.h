// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// console.h: text screen with 80 x 30 characters in a framebuffer. Part of the
// BIOS, but independent of the Pi model

#pragma once
#include <stdint.h>
#include "image.h"

// Framebuffer as we get it from the firmware
struct framebuffer {
    uintptr_t address;
    uint32_t  width, height;    // at least 640 x 480 pixels
    uint32_t  pitch;            // bytes from one line to the next
    uint32_t  bits;             // per pixel, 16 or 32
    int       swapped;          // 1 = red and blue are the other way round
    uint32_t  opaque;           // with 32 bits: also set these bits
};

// Clear the text buffer. It works without a screen, too, so that the column is
// right on the serial port
void console_init(void);

// Show the text buffer on a screen, enlarged if there is room. 0 = it does not
// fit
int  console_attach(const struct framebuffer *fb);
// The same without drawing, because console_graphics() follows
int  console_use(const struct framebuffer *fb);

// Print a character. Understands \r, \n, \b and these ANSI sequences:
//   ESC[...m                colors: 0, 1, 5, 7, 22, 25, 27, 30-37, 39,
//                           40-47, 49, 90-97, 100-107
//   ESC[r;cH  ESC[r;cf      cursor to row r and column c, from 1
//   ESC[nA B C D            cursor up, down, right, left
//   ESC[nJ                  erase: 0 = to the end, 1 = from the start, 2 = all
//   ESC[nK                  the same for the line
//   ESC[t;br                scroll only the lines t to b, ESC[r = all
//   ESC[s  ESC[u            remember the position and return to it
//   ESC[?25l  ESC[?25h      cursor off and on
void console_put(char c);

// Print the symbol of a character, also for \r, \n and the like
void console_symbol(uint8_t c);

// Give count characters from first on a new image: 16 bytes each, one for every
// line, bit 7 on the left. 0 instead of the images = the usual ones
void console_set_glyphs(unsigned first, unsigned count, const uint8_t *glyphs);
void console_get_glyphs(uint8_t *glyphs);       // all 256
uint32_t console_unicode(uint8_t c);    // the most similar character for a terminal

// Show or hide the cursor while waiting for a key
void console_cursor(int on);
int  console_column(void);      // 0 to 79, 80 = line is full
int  console_cursor_hidden(void);   // 1 = the program has turned it off

// Copy all 80 x 30 cells: characters in the lower 8 bits, the color above.
// Returns the position of the cursor, row * 256 + column
int  console_read(uint16_t *cells);

// With graphics the framebuffer belongs to the program. Text only goes to the text
// buffer and appears when graphics is off again. Modes: 0 = off, 1 = 640 x 480
// pixels, otherwise the large screen with at most this size
#define LARGE_MODE(width, height) ((int)((width) << 16 | (height)))
#define MODE_WIDTH(mode)          ((uint32_t)(mode) >> 16)
#define MODE_HEIGHT(mode)         ((uint32_t)(mode) & 0xFFFF)
int  console_graphics(int mode);    // returns the old mode
int  console_mode(void);
void console_draw(const struct image *image);
void console_draw_picture(const struct picture *picture);
void console_size(struct screen_size *size);

// The smallest number by which a monitor of this size has to be divided for a mode
uint32_t console_divisor(uint32_t width, uint32_t height, int mode);
