// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// find.c: find lines containing a text
//
// find [/v] [/c] [/n] [/i] "text" [file ...]
//   /v = lines without the text, /c = only count,
//   /n = with line numbers,      /i = ignore case
// Exit code: 0 = found, 1 = nothing found, 2 = error

#include <libintl.h>
#include "util.h"

static struct reader reader;
static int invert = 0, only_count = 0, show_number = 0, ignore_case = 0;

static int contains(const char *line, const char *text)
{
    for (;; line++) {
        int i = 0;
        while (text[i] && (ignore_case ? lower(line[i]) == lower(text[i])
                                       : line[i] == text[i])) i++;
        if (text[i] == 0) return 1;
        if (*line == 0) return 0;
    }
}

// returns the number of matches
static unsigned find(int64_t handle, const char *text, const char *name)
{
    static char line[4096];
    unsigned number = 0, found = 0;

    if (name[0]) {
        out("---------- ");
        out(name);
        out(only_count ? ": " : "\r\n");
    }
    reader_start(&reader, handle);
    while (read_text_line(&reader, line, sizeof line) >= 0) {
        number++;
        if (contains(line, text) == invert) continue;
        found++;
        if (only_count) continue;
        if (show_number) {
            out("[");
            out_num(number);
            out("]");
        }
        out(line);
        out("\r\n");
    }
    if (only_count) {
        out_num(found);
        out("\r\n");
    }
    return found;
}

uint64_t dos_main(const char *args)
{
    char text[PATH_SIZE], name[PATH_SIZE];
    int failed = 0;
    unsigned found = 0;

    while (*args == ' ') args++;
    while (*args == '/') {
        args = word(name, sizeof name, args);
        if      (equal(name, "/v")) invert = 1;
        else if (equal(name, "/c")) only_count = 1;
        else if (equal(name, "/n")) show_number = 1;
        else if (equal(name, "/i")) ignore_case = 1;
        else    *name = 0;
        if (*name == 0) break;
    }
    if (*args == 0 || *args == '/') {
        message(_("Usage: find [/v] [/c] [/n] [/i] \"text\" [file ...]"));
        return 2;
    }
    args = word(text, sizeof text, args);

    if (*args == 0) return find(HANDLE_IN, text, "") > 0 ? 0 : 1;
    while (*args) {
        args = word(name, sizeof name, args);
        int64_t handle = open_input("find", name);
        if (handle < 0) {
            failed = 1;
            continue;
        }
        found += find(handle, text, name);
        bdos_call(0x3E, handle);
    }
    return failed ? 2 : found > 0 ? 0 : 1;
}
