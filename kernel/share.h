// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// share.h: a program on core 1 shows the screen to somebody else and types for them

#pragma once
#include "devices.h"

// Functions 129h and 12Ah, see devices.h
void share_look(struct session_screen *s);
int  share_type(const char *keys, uint64_t count);

// For the BIOS: these keys are the same as those of a keyboard
int  share_ready(void);
char share_read(void);        // only after share_ready
