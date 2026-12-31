// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mirror.h: show the running session in the terminal of somebody else

#pragma once
#include <stddef.h>

void   mirror_size(int columns, int rows);  // of the terminal, also begins from scratch
// Is there something new for it? Looks at most 30 times per second. So whatever a slow
// connection cannot carry is left out, and only the newest state counts
int    mirror_changed(void);
size_t mirror_read(char *data, size_t room);
// Keys of the other side, in UTF-8. mirror_room() tells how many bytes fit
size_t mirror_room(void);
void   mirror_type(const char *data, size_t size);
