// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sort.c: sort lines
//
// sort [/r] [/+n] [file]      /r = reverse, /+n = from column n

#include <libintl.h>
#include "util.h"

#define TEXT_SIZE 0x100000      // 1 MB of text
#define MAX_LINES 32768

static struct reader reader;
static char  text[TEXT_SIZE];
static char *lines[MAX_LINES];
static char *merged[MAX_LINES];

static int column = 0, reverse = 0;

// Umlauts next to their base letters, ignore case
static uint8_t sort_key(char c)
{
    c = lower(c);
    switch ((uint8_t)c) {
        case 0x84: return 'a';          // ä
        case 0x94: return 'o';          // ö
        case 0x81: return 'u';          // ü
        case 0xE1: return 's';          // ß
        default:   return c;
    }
}

static const char *from_column(const char *s)
{
    for (int i = 0; i < column && *s; i++) s++;
    return s;
}

static int compare(const char *a, const char *b)
{
    a = from_column(a);
    b = from_column(b);
    while (*a && sort_key(*a) == sort_key(*b)) {
        a++;
        b++;
    }
    int d = sort_key(*a) - sort_key(*b);
    return reverse ? -d : d;
}

// Merge sort: equal lines keep their order
static void sort(int count)
{
    for (int width = 1; width < count; width *= 2) {
        for (int start = 0; start < count; start += 2 * width) {
            int a = start, b = start + width;
            int a_end = b < count ? b : count;
            int b_end = b + width < count ? b + width : count;
            for (int i = start; i < b_end || a < a_end; i++) {
                if (a < a_end
                    && (b >= b_end || compare(lines[a], lines[b]) <= 0))
                    merged[i] = lines[a++];
                else
                    merged[i] = lines[b++];
            }
        }
        for (int i = 0; i < count; i++)
            lines[i] = merged[i];
    }
}

uint64_t dos_main(const char *args)
{
    char arg[PATH_SIZE], name[PATH_SIZE];
    int used = 0, count = 0, n;

    name[0] = 0;
    while (*args == ' ') args++;
    while (*args) {
        args = word(arg, sizeof arg, args);
        if (equal(arg, "/r")) {
            reverse = 1;
        } else if (arg[0] == '/' && arg[1] == '+' && arg[2]) {
            for (const char *s = &arg[2]; *s >= '0' && *s <= '9'; s++)
                if (column < 100000) column = column * 10 + *s - '0';
            if (column > 0) column--;
        } else if (arg[0] == '/' || name[0]) {
            message(_("Usage: sort [/r] [/+n] [file]"));
            return 2;
        } else {
            for (int i = 0; (name[i] = arg[i]); i++)
                ;
        }
    }
    int64_t handle = open_input("sort", name);
    if (handle < 0) return 2;
    reader_start(&reader, handle);

    while ((n = read_text_line(&reader, &text[used], TEXT_SIZE - used)) >= 0) {
        if (count == MAX_LINES || used + n + 2 > TEXT_SIZE) {
            message(_("sort: text is too large"));
            return 2;
        }
        lines[count++] = &text[used];
        used += n + 1;
    }
    sort(count);
    for (int i = 0; i < count; i++) {
        out(lines[i]);
        out("\r\n");
    }
    return 0;
}
