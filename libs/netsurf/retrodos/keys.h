// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keys.h: what surface.c and main.c agree on

#pragma once

#define CTRL_KEY(c) ((c) - 'a' + 1)

// Characters get to NetSurf as a key with this number plus their Unicode
#define KEY_CHARACTER 0x200000

// Keys for the whole browser. Codes as from key_read(), returns 1 if it was one
int netsurf_shortcut(int c, int scan, int modifiers);
