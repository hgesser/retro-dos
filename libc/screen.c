// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// screen.c: the screen as an array, printed with ANSI sequences

#include <stdio.h>
#include <string.h>
#include "internal.h"
#include "screen.h"

uint16_t screen[SCREEN_HEIGHT][SCREEN_WIDTH];

static uint16_t shown[SCREEN_HEIGHT][SCREEN_WIDTH];     // already printed
static int active = 0;
static int cursor_x = 0, cursor_y = 0, cursor_on = 1;   // wanted
static int at_x, at_y, on, now;                         // real, now = color

static char buf[512];
static int  used = 0;

static void send(void)
{
    if (used > 0) bdos_call3(0x40, HANDLE_OUT, (uint64_t)buf, used);
    used = 0;
}

static void add(const char *s)
{
    int n = strlen(s);
    if (used + n > (int)sizeof buf) send();
    memcpy(buf + used, s, n);
    used += n;
}

static void move_to(int x, int y)
{
    char s[24];
    if (x == at_x && y == at_y) return;
    sprintf(s, "\x1b[%d;%dH", y + 1, x + 1);
    add(s);
    at_x = x;
    at_y = y;
}

static void set_color(int c)
{
    static const char ansi[] = "04261537";      // PC color -> ANSI color
    char s[24];
    if (c == now) return;
    sprintf(s, "\x1b[%s%c;%s%cm", c & 0x08 ? "9" : "3", ansi[c & 7],
            c & 0x80 ? "10" : "4", ansi[c >> 4 & 7]);
    add(s);
    now = c;
}

static void put_cell(int x, int y, uint16_t cell)
{
    uint8_t c = cell;
    move_to(x, y);
    set_color(cell >> 8);
    if (c == 0) c = ' ';
    if ((c >= '\a' && c <= '\r') || c == 0x1B) {
        send();                         // these have an effect, but here we want the symbol
        bdos_call(0x109, c);
    } else {
        char s[2] = { c, 0 };
        add(s);
    }
    at_x++;
    // At the end of a line, and because a terminal on the serial port does not
    // show the arrows below 32: set the position again
    if (at_x == SCREEN_WIDTH || c < ' ') at_x = -1;
}

void screen_update(void)
{
    if (!active) {
        active = 1;
        add("\x1b[0m\x1b[2J");
        memset(shown, 0xFF, sizeof shown);
        at_x = at_y = now = on = -1;
    }
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
        for (int x = 0; x < SCREEN_WIDTH; x++) {
            if (screen[y][x] == shown[y][x]) continue;
            shown[y][x] = screen[y][x];
            put_cell(x, y, screen[y][x]);
        }
    }
    if (cursor_on) move_to(cursor_x, cursor_y);
    if (cursor_on != on) add(cursor_on ? "\x1b[?25h" : "\x1b[?25l");
    on = cursor_on;
    send();
}

// Terminal and console scroll by themselves, that is much less output than
// writing all lines again
void screen_scroll(int top, int bottom, int color)
{
    uint16_t blank = color << 8 | ' ';
    if (!active) screen_update();
    size_t size = (bottom - top) * sizeof screen[0];
    memmove(screen[top], screen[top + 1], size);
    memmove(shown[top], shown[top + 1], size);
    for (int x = 0; x < SCREEN_WIDTH; x++)
        screen[bottom][x] = shown[bottom][x] = blank;

    char s[40];
    set_color(color);
    sprintf(s, "\x1b[%d;%dr\x1b[%d;1H\n\x1b[r", top + 1, bottom + 1,
            bottom + 1);
    add(s);
    at_x = at_y = 0;                    // ESC[r moves the cursor to the top
}

void screen_cursor(int x, int y, int visible)
{
    cursor_on = visible && x >= 0 && x < SCREEN_WIDTH
                && y >= 0 && y < SCREEN_HEIGHT;
    if (!cursor_on) return;
    cursor_x = x;
    cursor_y = y;
}

int screen_read(uint16_t cells[SCREEN_HEIGHT][SCREEN_WIDTH])
{
    return bdos_call(0x102, (uint64_t)cells);
}

void screen_leave(void)
{
    if (!active) return;
    screen_update();
    active = 0;
    add("\x1b[0m\x1b[?25h");
    send();
}

void screen_close(void)
{
    if (!active) return;
    active = 0;
    add("\x1b[0m\x1b[2J\x1b[H\x1b[?25h");
    send();
}
