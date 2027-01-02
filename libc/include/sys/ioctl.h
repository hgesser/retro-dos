// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/ioctl.h: only the size of the screen
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
#define TIOCGWINSZ 0x5413
#define FIONREAD   0x541B           // int *: is something waiting? 0 or 1

int ioctl(int handle, unsigned long what, ...);

#ifdef __cplusplus
}
#endif
