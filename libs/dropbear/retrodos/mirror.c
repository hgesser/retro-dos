// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mirror.c: show the running session in the terminal of somebody else
//
// The kernel tells what the screen shows. We remember what the terminal shows and send
// what is different. If it has fewer lines than the screen, it shows those around the
// cursor

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "cp437.h"
#include "devices.h"
#include "mirror.h"
#include "screen.h"

#define W SCREEN_WIDTH
#define H SCREEN_HEIGHT
#define INTERVAL 33333                  // microseconds
#define USUAL    0x0700                 // light gray on black

struct cell { uint32_t unicode, color; };

static struct session_screen session;
static struct cell shown[H][W];         // on the terminal, unicode 0 = we do not know
static int columns, rows;               // that we use there
static int top;                         // the first line of the screen that is visible
static int terminal_rows;
static int begin;                       // clear the terminal first
static int cursor, hidden;              // there
static uint64_t looked;                 // when

// The next part for the terminal. In the worst case every cell has its own color, and
// a few cells in between are cheaper to print again than to skip
static char   text[H * W * 32 + 1024];
static size_t size, sent;

static void add(const char *s)
{
    size_t n = strlen(s);
    memcpy(text + size, s, n);
    size += n;
}

static void add_go(int row, int column)
{
    size += sprintf(text + size, "\x1b[%d;%dH", row + 1, column + 1);
}

static void add_unicode(uint32_t u)
{
    if (u < 0x80) {
        text[size++] = u;
    } else if (u < 0x800) {
        text[size++] = 0xC0 | u >> 6;
        text[size++] = 0x80 | (u & 0x3F);
    } else {
        text[size++] = 0xE0 | u >> 12;
        text[size++] = 0x80 | (u >> 6 & 0x3F);
        text[size++] = 0x80 | (u & 0x3F);
    }
}

static void add_color(uint32_t color)
{
    static const uint8_t ansi[8] = { 0, 4, 2, 6, 1, 5, 3, 7 };
    int f = color >> 8 & 15, b = color >> 12 & 15;
    size += sprintf(text + size, "\x1b[0;%d;%dm", (f < 8 ? 30 : 90) + ansi[f & 7],
                    (b < 8 ? 40 : 100) + ansi[b & 7]);
}

void mirror_size(int new_columns, int new_rows)
{
    // Some terminals do not know their size
    if (new_columns <= 0 || new_rows <= 0) new_columns = 80, new_rows = 24;
    terminal_rows = new_rows;
    columns = new_columns < W ? new_columns : W;
    rows    = new_rows    < H ? new_rows    : H;
    top = 0;
    size = sent = 0;
    begin = 1;
    looked = 0;
}

// ---- What should be there ----

static struct cell want[H][W];

static void put_message(const char *s)
{
    int n = strlen(s), x = n < columns ? (columns - n) / 2 : 0;
    for (; *s && x < columns; s++, x++)
        want[rows / 2][x].unicode = cp437_to_unicode((uint8_t)*s);
}

static void look(void)
{
    bdos_call(0x129, (uint64_t)&session);
    int y = session.cursor >> 8;
    if (y < top) top = y;
    if (y >= top + rows) top = y - rows + 1;
    for (y = 0; y < rows; y++)
        for (int x = 0; x < columns; x++) {
            uint16_t c = session.cells[(top + y) * W + x];
            uint32_t u = session.unicode[c & 0xFF];
            // Never send control characters, whatever a program has printed
            if (u < 0x20 || (u >= 0x7F && u < 0xA0)) u = ' ';
            want[y][x] = (struct cell){ u, c & 0xFF00 };
            if (session.graphics) want[y][x] = (struct cell){ ' ', USUAL };
        }
    if (session.graphics) put_message(_("The program uses graphics, they are only on the screen"));
}

// ---- What is different ----

static int same(const struct cell *a, const struct cell *b)
{
    return a->unicode == b->unicode && a->color == b->color;
}

static int same_line(const struct cell *a, const struct cell *b)
{
    return memcmp(a, b, columns * sizeof *a) == 0;
}

static int empty_line(const struct cell *a)
{
    for (int x = 0; x < columns; x++)
        if (a[x].unicode != ' ') return 0;
    return 1;
}

// By how many lines has the text moved up? Then the terminal can do that, too, and keeps
// the lines that disappear for scrolling back
static int moved_up(void)
{
    int best = 0, most = 0;
    for (int n = 0; n < rows; n++) {
        int equal = 0;
        for (int y = 0; y + n < rows; y++)
            if (same_line(want[y], shown[y + n]) && !empty_line(want[y])) equal++;
        if (equal > most) most = equal, best = n;
    }
    return best;
}

static void scroll(int n)
{
    size += sprintf(text + size, "\x1b[0m\x1b[1;%dr\x1b[%d;1H", rows, rows);
    for (int i = 0; i < n; i++) add("\n");
    add("\x1b[r");
    memmove(shown[0], shown[n], (rows - n) * sizeof shown[0]);
    memset(shown[rows - n], 0, n * sizeof shown[0]);
}

static void start_terminal(void)
{
    add("\x1b[0m\x1b[r\x1b[H\x1b[2J");
    memset(shown, 0, sizeof shown);
    hidden = 0;
    cursor = -1;
    begin = 0;
    if (terminal_rows < H + 2) return;
    // There is room below the screen
    add_go(H + 1, 0);
    for (const char *s = _("Retro-DOS. To leave the session: Enter, then ~ and ."); *s; s++)
        add_unicode(cp437_to_unicode((uint8_t)*s));
}

static void compare(void)
{
    if (begin) start_terminal();
    int n = moved_up();
    if (n) {
        scroll(n);
        cursor = -1;
    }
    uint32_t color = 1;                 // none
    for (int y = 0; y < rows; y++) {
        int at = -1;                    // column of the cursor, -1 = in another line
        for (int x = 0; x < columns; x++) {
            if (same(&want[y][x], &shown[y][x])) continue;
            if (at < 0 || x - at > 6) {
                add_go(y, x);
                at = x;
            }
            for (; at <= x; at++) {
                if (want[y][at].color != color) add_color(color = want[y][at].color);
                add_unicode(want[y][at].unicode);
                shown[y][at] = want[y][at];
            }
            cursor = -1;
        }
    }
    // If the connection breaks, the terminal shall have its usual colors
    if (color != 1) add("\x1b[0m");
    int hide = session.hidden || session.graphics;
    int x = session.cursor & 0xFF, place = ((session.cursor >> 8) - top) << 8
                                          | (x < columns ? x : columns - 1);
    if (place != cursor) add_go(place >> 8, place & 0xFF);
    cursor = place;
    if (hide != hidden) add(hide ? "\x1b[?25l" : "\x1b[?25h");
    hidden = hide;
}

int mirror_changed(void)
{
    if (sent < size) return 1;
    if (!begin && net_micros() - looked < INTERVAL) return 0;
    size = sent = 0;
    look();
    compare();
    looked = net_micros();
    return size > 0;
}

size_t mirror_read(char *data, size_t room)
{
    size_t n = size - sent < room ? size - sent : room;
    memcpy(data, text + sent, n);
    sent += n;
    return n;
}

// ---- Keys ----

size_t mirror_room(void)
{
    int64_t n = bdos_call2(0x12A, 0, 0);
    return n > 0 ? n : 0;
}

void mirror_type(const char *data, size_t n)
{
    static uint32_t u;                  // a character that is not complete yet
    static int missing;                 // so many bytes of it
    char keys[256];
    size_t count = 0;
    for (size_t i = 0; i < n && count < sizeof keys; i++) {
        uint8_t c = data[i];
        if ((c & 0xC0) == 0x80) {
            if (missing == 0) continue;
            u = u << 6 | (c & 0x3F);
            if (--missing > 0) continue;
            c = cp437_from_unicode(u);
            if (c == 0) c = '?';
        } else if (c >= 0xC0) {
            missing = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
            u = c & (0x3F >> missing);
            continue;
        } else {
            missing = 0;
        }
        keys[count++] = c;
    }
    if (count) bdos_call2(0x12A, (uint64_t)keys, count);
    looked = 0;                         // show the effect without a delay
}
