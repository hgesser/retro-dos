// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// more.c: show text page by page
//
// more file   or   dir | more
// Space = next page, Enter = next line, q or Esc = quit

#include <libintl.h>
#include "util.h"

#define ROWS    29              // the screen has 30, one is for the message
#define COLUMNS 80

static struct reader reader;

// Wait for a key. Handle 0 is usually redirected, so we briefly point it back
// to the keyboard
static char wait_key(void)
{
    out_err(_("-- More --"));
    int64_t old = bdos_call2(0x46, HANDLE_IN, HANDLE_IN);
    char c = bdos_call(0x08, 0);
    bdos_call2(0x46, old, HANDLE_IN);
    out_err("\r\x1b[K");
    return c;
}

uint64_t dos_main(const char *args)
{
    char name[PATH_SIZE], text[256];
    int used = 0, column = 0, left = ROWS, last = 0, c;

    word(name, sizeof name, args);
    int64_t handle = open_input("more", name);
    if (handle < 0) return 1;
    reader_start(&reader, handle);

    while ((c = read_char(&reader)) >= 0) {
        // Line end of the Mac: \n without \r
        if (c == '\n' && last != '\r') text[used++] = '\r';
        last = c;
        if (c == '\t') {
            do {
                text[used++] = ' ';
                column++;
            } while (column % 8 != 0);
        } else {
            text[used++] = c;
            if (c == '\r') column = 0;
            else if (c != '\n') column++;
        }
        if (c == '\n' || column >= COLUMNS) {   // one screen line is full
            column = 0;
            left--;
        }
        if (left > 0 && used < 200) continue;

        bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
        used = 0;
        if (left <= 0) {
            c = read_char(&reader);             // is there anything left at
                                                // all?
            if (c < 0) break;
            reader.pos--;
            char key = wait_key();
            if (key == 'q' || key == 'Q' || key == 0x1B) return 0;
            left = key == '\r' ? 1 : ROWS;
        }
    }
    bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
    if (column > 0) out("\r\n");
    return 0;
}
