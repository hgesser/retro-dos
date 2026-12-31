// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keys.h: the keyboard, for programs on another computer

#pragma once
#include <stddef.h>
#include <stdint.h>

int  keys_waiting(void);                // also looks after the network
// One key as the console of Linux sends it, in UTF-8. Returns the size
#define KEY_ROOM 32
size_t keys_raw(char *data, int cursor_keys);
// The usual input: a line that can be corrected, with \n at the end. Ctrl-Z ends the
// input. keys_line() takes what is waiting, 1 = the line is complete
int  keys_line(void);
size_t keys_take(char *data, size_t room);
size_t keys_utf8(char *to, uint8_t c);  // one character from CP437, at most 3 bytes
