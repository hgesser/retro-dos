// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// util.h: helper functions for programs that process text

#pragma once
#include <stdint.h>
#include "bdos.h"

void out(const char *s);                // output, can be redirected
void out_err(const char *s);            // messages, always to the screen
void message(const char *s);            // the same with a line end

// copy the next word to dst (at most size bytes), returns the rest of the line.
// "..." keeps spaces together
const char *word(char *dst, int size, const char *s);
int  equal(const char *a, const char *b);   // ignores case
char lower(char c);                         // also umlauts (CP437)
void out_num(unsigned n);

// Open a file, "" = input of the program. Reports errors itself
int64_t open_input(const char *program, const char *name);

// read line by line
struct reader {
    int64_t handle;
    int     pos, size;
    char    buf[4096];
};
void reader_start(struct reader *r, int64_t handle);
int  read_char(struct reader *r);           // -1 = end
// Line without the line end, returns the length, -1 = end. Longer lines come in
// several pieces
int  read_text_line(struct reader *r, char *line, int size);
