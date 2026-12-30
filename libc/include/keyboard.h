// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// keyboard.h: keys as from the PC BIOS (int 16h). The ASCII code at the bottom,
// 0 for special keys, the scan code in bits 8 to 15

#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#define KEY_SHIFT 0x03
#define KEY_CTRL  0x04
#define KEY_ALT   0x08

int      key_ready(void);           // is a key waiting?
unsigned key_read(void);            // wait for a key
int      key_break(void);           // was Ctrl-C pressed? Other keys
                                    // stay in place
int      key_shift(void);           // modifier keys of the waiting key,
                                    // 0 = no key. Ctrl-C arrives as a key
                                    // instead of ending the program

#ifdef __cplusplus
}
#endif
