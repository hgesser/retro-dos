// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keys.h: special keys as Vim gets them. They do not start with ESC as in other terminals,
// so Vim need not wait after ESC whether more will follow

#pragma once

#define KEY_LEAD "\377"             // no key sends this character
#define KEY_CODE(letter) KEY_LEAD letter ";*~"
