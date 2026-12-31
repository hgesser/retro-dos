// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keymap.h: keyboard layouts, which character is on which key

#pragma once
#include <stdint.h>

struct layout;
extern const struct layout *const layout_us;

const struct layout *layout_find(const char *name);     // 0 = there is none
const char *layout_name(const struct layout *l);        // at most 3 characters

// Character on a key, by its USB number from 4 on. 0 = none. The accents below wait
// for the next character
char layout_char(const struct layout *l, uint8_t key, int shift, int caps_lock);
char layout_altgr(const struct layout *l, uint8_t key);

#define ACCENT_LAST 4           // 1 to 4
char accent_alone(char accent);
char accent_with(char accent, char c);      // 0 = not in code page 437
