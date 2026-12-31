// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// man.c: shows the manual page of a program
//
// man [name]      without a name: list of all pages
//
// The pages are finished texts in a:\dos\man\<language>, see man/README.md. "x\bx"
// is a bold character and "_\bx" an underlined one, here they become colors

#include <ctype.h>
#include <io.h>
#include <keyboard.h>
#include <libintl.h>
#include <screen.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "util.h"

#define DIRECTORY "a:\\dos\\man"
#define MAX_SIZE  0x100000
#define ROWS      (SCREEN_HEIGHT - 1)   // the last line is for messages

#define BOLD      0x100                 // in the cells of a line
#define UNDERLINE 0x200

// PC colors, background * 16 + foreground
#define COLOR_TEXT      0x07
#define COLOR_EDGE      0x03            // first and last line
#define COLOR_HEADING   0x0E
#define COLOR_BOLD      0x0F
#define COLOR_UNDERLINE 0x0B
#define COLOR_FOUND     0x2F
#define COLOR_STATUS    0x70

struct line {
    uint16_t cells[SCREEN_WIDTH];
    int      length;
};

static struct line *lines;
static int count;
static char search[40];

// ---- Reading ----

// "de_DE.UTF-8" -> "de", like gettext. Without LANG it is English
static void language(char lang[9])
{
    const char *s = getenv("LANG");
    int n = 0;
    for (; s && n < 8 && isalpha((unsigned char)*s); s++) lang[n++] = tolower(*s);
    lang[n] = 0;
    if (n == 0) strcpy(lang, "en");
}

static FILE *open_page(const char *lang, const char *name)
{
    char path[80];
    snprintf(path, sizeof path, DIRECTORY "\\%s\\%s.txt", lang, name);
    return fopen(path, "rb");
}

// Fill lines, 0 = not enough memory or damaged
static int read_page(FILE *f)
{
    if (fseek(f, 0, SEEK_END) != 0) return 0;
    long size = ftell(f);
    if (size <= 0 || size > MAX_SIZE) return 0;
    rewind(f);
    char *text = malloc(size);
    if (!text || fread(text, 1, size, f) != (size_t)size) return 0;

    int max = 1;
    for (long i = 0; i < size; i++) max += text[i] == '\n';
    lines = calloc(max, sizeof *lines);
    if (!lines) return 0;

    struct line *l = lines;
    int at = 0;
    for (long i = 0; i < size; i++) {
        uint8_t c = text[i];
        if (c == '\n') {
            l++;
            at = 0;
        } else if (c == '\b') {
            if (at > 0) at--;
        } else if (c >= ' ' && at < SCREEN_WIDTH) {
            uint16_t old = at < l->length ? l->cells[at] : 0;
            if ((uint8_t)old == c)        c = (uint8_t)old, old |= BOLD;
            else if ((uint8_t)old == '_') old |= UNDERLINE;
            l->cells[at++] = (old & (BOLD | UNDERLINE)) | c;
            if (at > l->length) l->length = at;
        }
    }
    count = l - lines + (l->length > 0);
    free(text);
    return count > 0;
}

// ---- Searching ----

// Does the text begin in this column?
static int found_at(const struct line *l, int column)
{
    int n = strlen(search);
    if (n == 0 || column + n > l->length) return 0;
    for (int i = 0; i < n; i++)
        if (lower((char)l->cells[column + i]) != lower(search[i])) return 0;
    return 1;
}

// Next line from "from" on with the text, step 1 or -1. -1 = none
static int find(int from, int step)
{
    for (int i = from; i >= 0 && i < count; i += step)
        for (int x = 0; x < lines[i].length; x++)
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
    // Headings are bold and begin at the very left
    int heading = l->length > 0 && (l->cells[0] & BOLD);
    int edge = number == 0 || (number == count - 1 && l->cells[0] > ' ');
    for (int x = 0; x < l->length; x++) {
        uint16_t c = l->cells[x];
        int color = edge            ? COLOR_EDGE
                  : heading         ? COLOR_HEADING
                  : c & UNDERLINE   ? COLOR_UNDERLINE
                  : c & BOLD        ? COLOR_BOLD : COLOR_TEXT;
        screen[y][x + 1] = color << 8 | (uint8_t)c;
        if (x + 2 == SCREEN_WIDTH) break;
    }
    int n = strlen(search);
    for (int x = 0; x < l->length; x++)
        if (found_at(l, x))
            for (int i = x; i < x + n && i + 1 < SCREEN_WIDTH; i++)
                screen[y][i + 1] = COLOR_FOUND << 8 | (screen[y][i + 1] & 0xFF);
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
    if (n > 0) strcpy(search, text);        // nothing = the same again
    return search[0] != 0;
}

static void view(const char *name)
{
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
            snprintf(text, sizeof text, "%s  %d%%", name, end * 100 / count);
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
            case 'q': case 'Q': case 0x1B: case 0x03: return;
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
        if (!search[0]) continue;
        int line = find(from, step);
        if (line < 0)          message = _("Not found");
        else                   top = line;
    }
}

static void print(void)
{
    for (int i = 0; i < count; i++) {
        for (int x = 0; x < lines[i].length; x++) putchar((uint8_t)lines[i].cells[x]);
        putchar('\n');
    }
}

int main(int argc, char **argv)
{
    const char *name = argc == 2 ? argv[1] : "index";
    char lang[9];
    if (argc > 2 || name[0] == '-' || (name[0] == '/' && name[1])) {
        fprintf(stderr, _("Usage: man [name]\n"));
        return 2;
    }
    language(lang);
    FILE *f = 0;
    if (strlen(name) < 40 && !strpbrk(name, "\\/:*?\"<>|.")) {
        f = open_page(lang, name);
        if (!f) f = open_page("en", name);
    }
    if (!f) {
        fprintf(stderr, _("man: there is no page about %s, \"man\" lists all of them\n"),
                name);
        return 1;
    }
    int ok = read_page(f);
    fclose(f);
    if (!ok) {
        fprintf(stderr, _("man: cannot read the page about %s\n"), name);
        return 1;
    }
    if (isatty(0) && isatty(1)) {
        view(argc == 2 ? name : "man");
        screen_close();
    } else {
        print();
    }
    return 0;
}
