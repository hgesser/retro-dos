// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// less.c: shows a text file, also backwards and with search
//
// less file   or   dir | less
//
// The screen and the keys are in tools/pager.c, man uses them, too

#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "pager.h"
#include "util.h"

#define TAB 8

static struct reader reader;

// 0 = not enough memory
static int read_text(int64_t handle)
{
    int column = 0, c;
    reader_start(&reader, handle);
    while ((c = read_char(&reader)) >= 0) {
        int ok = 1;
        if (c == '\n') {
            ok = pager_end_line();
            column = 0;
        } else if (c == '\t') {
            do ok = pager_put(' ');
            while (ok && ++column % TAB != 0);
        } else if (c != '\r') {
            // Control characters would confuse the screen
            ok = pager_put(c < ' ' || c == 0x7F ? '.' : c);
            column++;
        }
        if (!ok) return 0;
    }
    return column == 0 || pager_end_line();
}

int main(int argc, char **argv)
{
    const char *file = argc == 2 ? argv[1] : "";
    if (argc > 2 || (argc == 1 && isatty(HANDLE_IN)) || strcmp(file, "/?") == 0
        || file[0] == '-') {
        fprintf(stderr, _("Usage: less file   or   command | less\n"));
        return 2;
    }
    int64_t handle = open_input("less", file);
    if (handle < 0) return 1;
    int ok = read_text(handle);
    if (handle != HANDLE_IN) bdos_call(0x3E, handle);
    if (!ok) {
        fprintf(stderr, _("less: the text is too long for the memory\n"));
        return 1;
    }
    if (!isatty(HANDLE_OUT)) {
        pager_print();
        return 0;
    }

    const char *name = file;                // only the last part of the path
    for (const char *s = file; *s; s++)
        if (*s == '\\' || *s == '/' || *s == ':') name = s + 1;
    // After reading a pipe the keys have to come from the keyboard again
    int64_t old = bdos_call2(0x46, HANDLE_IN, HANDLE_IN);
    pager_view(name, 0);
    bdos_call2(0x46, old, HANDLE_IN);
    return 0;
}
