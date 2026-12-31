// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// terminal.h: a terminal like the console of Linux (TERM=linux), for what programs on
// another computer print. It knows more sequences than our console, and UTF-8

#pragma once
#include <stddef.h>
#include <stdint.h>

void terminal_start(void);          // begins with what is on the screen
void terminal_write(const char *data, size_t size);
void terminal_show(void);           // bring everything new to the screen
void terminal_end(void);

int  terminal_changed(void);        // is there something for terminal_show()?
int  terminal_cursor_keys(void);    // 1 = the other side wants ESC O A, not ESC [ A

// Answers to questions like "where is the cursor?", for the other side
size_t terminal_answer(char *data, size_t room);
int    terminal_has_answer(void);

// Convert text without a terminal, only the characters. Returns the size, to needs as
// much room as from has. The state between two calls is in *state, at first 0
size_t terminal_convert(char *to, const char *from, size_t size, uint32_t *state);
