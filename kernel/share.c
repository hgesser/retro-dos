// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// share.c: a program on core 1 shows the screen to somebody else and types for them

#include "bdos.h"
#include "console.h"
#include "core.h"
#include "share.h"

#define KEYS 256

static char     keys[KEYS];
static unsigned first = 0, count = 0;

void share_look(struct session_screen *s)
{
    s->cursor   = console_read(s->cells);
    s->hidden   = console_cursor_hidden();
    s->graphics = console_mode() != 0;
    s->reserved = 0;
    for (int c = 0; c < 256; c++) s->unicode[c] = console_unicode(c);
}

int share_type(const char *new, uint64_t n)
{
    if (core_number() == 0) return ERR_ACCESS;
    uint64_t room = KEYS - count;
    if (n == 0) return room;
    if (n > room) return ERR_TOO_MANY;
    for (uint64_t i = 0; i < n; i++) keys[(first + count++) % KEYS] = new[i];
    return 0;
}

int share_ready(void)
{
    return count > 0;
}

char share_read(void)
{
    char c = keys[first];
    first = (first + 1) % KEYS;
    count--;
    return c;
}
