// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// keys.c: the keyboard, for programs on another computer

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "bdos.h"
#include "cp437.h"
#include "keys.h"

#define CTRL_D 4
#define ESC    27

int keys_waiting(void)
{
    return bdos_call(0x0B, 0) != 0;
}

// Next character of a sequence. A sequence arrives in one piece, so after a short pause
// it was a single key: -1
static int next_char(void)
{
    clock_t start = clock();
    while (!keys_waiting())
        if (clock() - start > 5) return -1;
    return bdos_call(0x08, 0) & 0xFF;
}

static size_t put_utf8(char *to, uint8_t c)
{
    uint32_t u = c < 0x80 ? c : cp437_to_unicode(c);
    if (u < 0x80) {
        to[0] = u;
        return 1;
    }
    if (u < 0x800) {
        to[0] = 0xC0 | u >> 6;
        to[1] = 0x80 | (u & 0x3F);
        return 2;
    }
    to[0] = 0xE0 | u >> 12;
    to[1] = 0x80 | (u >> 6 & 0x3F);
    to[2] = 0x80 | (u & 0x3F);
    return 3;
}

// Our keyboard and most terminals on the serial port name some keys like xterm does
static const char *const translations[][2] = {
    { "[H",   "[1~" }, { "[F",   "[4~" }, { "OH",   "[1~" }, { "OF",   "[4~" },
    { "OP",   "[[A" }, { "OQ",   "[[B" }, { "OR",   "[[C" }, { "OS",   "[[D" },
    { "[11~", "[[A" }, { "[12~", "[[B" }, { "[13~", "[[C" }, { "[14~", "[[D" },
    { "[15~", "[[E" }, { "OA",   "[A"  }, { "OB",   "[B"  }, { "OC",   "[C"  },
    { "OD",   "[D"  },
};

size_t keys_raw(char *data, int cursor_keys)
{
    int c = bdos_call(0x08, 0) & 0xFF;
    if (c == CTRL_C) bdos_call(0x33, BREAK_CLEAR);
    if (c != ESC) return put_utf8(data, c);

    data[0] = ESC;
    c = next_char();
    if (c < 0) return 1;
    if (c != '[' && c != 'O') return 1 + put_utf8(data + 1, c);     // Alt sends ESC

    char s[KEY_ROOM - 8];
    size_t n = 0;
    s[n++] = c;
    while (n < sizeof s - 1) {
        c = next_char();
        if (c < 0) break;
        s[n++] = c;
        if (c >= '@' && c <= '~' && !(n == 2 && c == '[')) break;
    }
    s[n] = 0;
    for (unsigned i = 0; i < sizeof translations / sizeof *translations; i++)
        if (strcmp(s, translations[i][0]) == 0) {
            strcpy(s, translations[i][1]);
            break;
        }
    if (cursor_keys && s[0] == '[' && s[1] >= 'A' && s[1] <= 'D' && s[2] == 0) s[0] = 'O';
    n = strlen(s);
    memcpy(data + 1, s, n);
    return 1 + n;
}

// ---- Lines ----

static char     line[1024];
static unsigned size, taken;
static int      complete;

int keys_line(void)
{
    while (!complete && keys_waiting()) {
        uint8_t c = bdos_call(0x08, 0);
        if (c == '\r' || c == '\n') {
            line[size++] = '\n';
            complete = 1;
            printf("\n");
        } else if (c == CTRL_Z || c == CTRL_D) {
            complete = 1;               // an empty line is the end
        } else if (c == '\b' || c == 0x7F) {
            if (size == 0) continue;
            do size--; while (size > 0 && (line[size] & 0xC0) == 0x80);
            printf("\b \b");
        } else if (c >= ' ' && size < sizeof line - 4) {
            size += put_utf8(line + size, c);
            printf("%c", c);
        }
        fflush(stdout);
    }
    return complete;
}

size_t keys_take(char *data, size_t room)
{
    size_t n = size - taken < room ? size - taken : room;
    memcpy(data, line + taken, n);
    taken += n;
    if (taken == size) size = taken = complete = 0;
    return n;
}
