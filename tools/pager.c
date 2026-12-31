// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// pager.c: shows a text on the whole screen, for man and less

#include <keyboard.h>
#include <libintl.h>
#include <screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pager.h"
#include "util.h"

#define ROWS (SCREEN_HEIGHT - 1)        // the last line is for messages
#define NAME 28                         // characters of the name in the last line

// PC colors, background * 16 + foreground
#define COLOR_TEXT      0x07
#define COLOR_EDGE      0x03            // first and last line of a manual page
#define COLOR_HEADING   0x0E
#define COLOR_BOLD      0x0F
#define COLOR_UNDERLINE 0x0B
#define COLOR_FOUND     0x2F
#define COLOR_STATUS    0x70

// A line of the screen. If a line of the text is longer, it has several of them. Their
// cells follow each other, so the search also finds what is at the edge
struct line {
    size_t start;                       // in cells
    size_t before, rest;                // cells of the whole line in front of start,
                                        // and from there to its end
};

static uint16_t *cells;
static size_t used, room, line_start;
static struct line *lines;
static int count, line_room;
static int manual;
static char search[40];             // in lower case
static int  search_length;

// ---- Text ----

int pager_put(uint16_t cell)
{
    if (used == room) {
        size_t more = room ? room * 2 : 0x8000;
        uint16_t *p = realloc(cells, more * sizeof *p);
        if (!p) return 0;
        cells = p;
        room = more;
    }
    cells[used++] = cell;
    return 1;
}

int pager_end_line(void)
{
    size_t at = line_start;
    do {
        if (count == line_room) {
            int more = line_room ? line_room * 2 : 1024;
            struct line *p = realloc(lines, more * sizeof *p);
            if (!p) return 0;
            lines = p;
            line_room = more;
        }
        lines[count++] = (struct line){ at, at - line_start, used - at };
        at += SCREEN_WIDTH;
    } while (at < used);
    line_start = used;
    return 1;
}

static int length(const struct line *l)
{
    return l->rest < SCREEN_WIDTH ? (int)l->rest : SCREEN_WIDTH;
}

void pager_print(void)
{
    // In blocks, because putchar() asks the BDOS about the handle every time
    static char block[4096];
    size_t n = 0;
    for (int i = 0; i < count; i++) {
        const struct line *l = &lines[i];
        for (int x = 0; x < length(l); x++) block[n++] = (char)cells[l->start + x];
        if (l->rest <= SCREEN_WIDTH) block[n++] = '\n';
        if (n > sizeof block - SCREEN_WIDTH - 1 || i == count - 1) {
            fwrite(block, 1, n, stdout);
            n = 0;
        }
    }
}

// ---- Searching ----

// Does the text begin in this column? A negative one is in the line above
static int found_at(const struct line *l, int column)
{
    int n = search_length;
    if (n == 0 || column + (int)l->before < 0 || column + n > (int)l->rest) return 0;
    const uint16_t *c = cells + l->start + column;
    for (int i = 0; i < n; i++)
        if (lower((char)c[i]) != search[i]) return 0;
    return 1;
}

// Next line from "from" on with the text, step 1 or -1. -1 = none
static int find(int from, int step)
{
    for (int i = from; i >= 0 && i < count; i += step)
        for (int x = 0; x < length(&lines[i]); x++)
            if (found_at(&lines[i], x)) return i;
    return -1;
}

// ---- Showing ----

static void put(int x, int y, const char *s, int color)
{
    for (; *s && x < SCREEN_WIDTH; s++) screen[y][x++] = color << 8 | (uint8_t)*s;
}

static void status(const char *text)
{
    for (int x = 0; x < SCREEN_WIDTH; x++) screen[ROWS][x] = COLOR_STATUS << 8 | ' ';
    put(1, ROWS, text, COLOR_STATUS);
}

static void show_line(int y, int number)
{
    for (int x = 0; x < SCREEN_WIDTH; x++) screen[y][x] = COLOR_TEXT << 8 | ' ';
    if (number >= count) return;

    const struct line *l = &lines[number];
    const uint16_t *text = cells + l->start;
    const int left = manual ? 1 : 0, end = length(l);
    // Headings are bold and begin at the very left
    int heading = manual && end > 0 && (text[0] & PAGER_BOLD);
    int edge = manual && (number == 0 || (number == count - 1 && end > 0 && text[0] > ' '));
    for (int x = 0; x < end && x + left < SCREEN_WIDTH; x++) {
        int color = edge                       ? COLOR_EDGE
                  : heading                    ? COLOR_HEADING
                  : text[x] & PAGER_UNDERLINE  ? COLOR_UNDERLINE
                  : text[x] & PAGER_BOLD       ? COLOR_BOLD : COLOR_TEXT;
        screen[y][x + left] = color << 8 | (uint8_t)text[x];
    }
    int n = search_length;
    for (int x = 1 - n; x < end; x++)
        if (found_at(l, x))
            for (int i = x; i < x + n; i++)
                if (i >= 0 && i + left < SCREEN_WIDTH)
                    screen[y][i + left] = COLOR_FOUND << 8 | (screen[y][i + left] & 0xFF);
}

// Type the text to search for, 0 = cancelled
static int ask(void)
{
    char text[sizeof search] = "", message[60];
    int n = 0;
    for (;;) {
        snprintf(message, sizeof message, "/%s", text);
        status(message);
        screen_cursor(n + 2, ROWS, 1);
        screen_update();
        unsigned key = key_read();
        uint8_t c = key;
        if (c == 0x1B || c == 0x03) return 0;
        if (c == '\r') break;
        if (c == '\b') {
            if (n == 0) return 0;
            text[--n] = 0;
        } else if (c >= ' ' && c != 0x7F && n < (int)sizeof text - 1) {
            text[n++] = c;
            text[n] = 0;
        }
    }
    if (n > 0) {                            // nothing = the same again
        for (int i = 0; i < n; i++) search[i] = lower(text[i]);
        search_length = n;
    }
    return search_length > 0;
}

void pager_view(const char *name, int is_manual)
{
    manual = is_manual;
    int top = 0, last = count > ROWS ? count - ROWS : 0;
    const char *message = 0;
    for (;;) {
        char text[SCREEN_WIDTH];
        if (top > last) top = last;
        if (top < 0) top = 0;
        for (int y = 0; y < ROWS; y++) show_line(y, top + y);
        if (message) {
            status(message);
        } else {
            int end = top + ROWS < count ? top + ROWS : count;
            snprintf(text, sizeof text, "%.*s%s%d%%", NAME, name, *name ? "  " : "",
                     count ? (int)((int64_t)end * 100 / count) : 100);
            status(text);
            const char *keys = _("Space next  b back  / search  n again  q quit");
            put(SCREEN_WIDTH - 1 - (int)strlen(keys), ROWS, keys, COLOR_STATUS);
        }
        message = 0;
        screen_cursor(SCREEN_WIDTH - 1, ROWS, 1);
        screen_update();

        while (!key_shift())                // so Ctrl-C arrives as a key, too
            if (key_ready()) break;
        unsigned key = key_read();
        int from = -1, step = 1;
        switch (key & 0xFF) {
            case 'q': case 'Q': case 0x1B: case 0x03:
                screen_close();
                return;
            case ' ': case 'f':  top += ROWS;       continue;
            case 'b':            top -= ROWS;       continue;
            case '\r': case 'j': top++;             continue;
            case 'k':            top--;             continue;
            case 'g':            top = 0;           continue;
            case 'G':            top = last;        continue;
            case '/':
                if (!ask()) continue;
                from = top;
                break;
            case 'n':
                from = top + 1;
                break;
            case 'N':
                from = top - 1;
                step = -1;
                break;
            case 0:
            case 0xE0:
                switch (key >> 8 & 0xFF) {
                    case 0x48: top--;               break;  // up
                    case 0x50: top++;               break;  // down
                    case 0x49: top -= ROWS;         break;  // page up
                    case 0x51: top += ROWS;         break;  // page down
                    case 0x47: top = 0;             break;  // home
                    case 0x4F: top = last;          break;  // end
                }
                continue;
            default:
                continue;
        }
        if (search_length == 0) continue;
        int line = find(from, step);
        if (line < 0)          message = _("Not found");
        else                   top = line;
    }
}
