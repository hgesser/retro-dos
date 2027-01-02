// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// man.c: shows the manual page of a program
//
// man [name]      without a name: list of all pages. "man ls" shows the page of busybox, since
//                 ls.com is a link to it
//
// The pages are finished texts in a:\dos\man\<language>, see man/README.md. "x\bx"
// is a bold character and "_\bx" an underlined one, here they become colors.
// The screen and the keys are in tools/pager.c, less uses them, too

#include <ctype.h>
#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pager.h"

#define DIRECTORY "a:\\dos\\man"
#define LINKS     "a:\\dos\\unix"
#define MAX_SIZE  0x100000
#define WIDTH     79                    // of a page, one column is free at the left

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

// "ls" -> "busybox": the program behind a link in \dos\unix, see kernel/program.h. 0 = none
static int link_target(const char *name, char target[64])
{
    char path[80];
    snprintf(path, sizeof path, LINKS "\\%s.com", name);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const int found = fscanf(f, "#!link %63[^.\r\n]", target) == 1 && !strpbrk(target, "\\/:");
    fclose(f);
    return found;
}

// Pass the page to the pager, 0 = not enough memory or damaged
static int read_page(FILE *f)
{
    if (fseek(f, 0, SEEK_END) != 0) return 0;
    long size = ftell(f);
    if (size <= 0 || size > MAX_SIZE) return 0;
    rewind(f);
    char *text = malloc(size);
    if (!text || fread(text, 1, size, f) != (size_t)size) return 0;

    uint16_t line[WIDTH];
    int at = 0, length = 0, ok = 1;
    for (long i = 0; i <= size && ok; i++) {
        uint8_t c = i < size ? text[i] : '\n';
        if (c == '\n') {
            if (i == size && length == 0) break;
            for (int x = 0; x < length && ok; x++) ok = pager_put(line[x]);
            ok = ok && pager_end_line();
            at = length = 0;
        } else if (c == '\b') {
            if (at > 0) at--;
        } else if (c >= ' ' && at < WIDTH) {
            uint16_t old = at < length ? line[at] : 0;
            if ((uint8_t)old == c)        old |= PAGER_BOLD;
            else if ((uint8_t)old == '_') old |= PAGER_UNDERLINE;
            line[at++] = (old & (PAGER_BOLD | PAGER_UNDERLINE)) | c;
            if (at > length) length = at;
        }
    }
    free(text);
    return ok;
}

int main(int argc, char **argv)
{
    const char *name = argc == 2 ? argv[1] : "index";
    char lang[9], target[64];
    if (argc > 2 || name[0] == '-' || (name[0] == '/' && name[1])) {
        fprintf(stderr, _("Usage: man [name]\n"));
        return 2;
    }
    language(lang);
    FILE *f = 0;
    if (strlen(name) < 40 && !strpbrk(name, "\\/:*?\"<>|.")) {
        f = open_page(lang, name);
        if (!f) f = open_page("en", name);
        if (!f && link_target(name, target)) {
            f = open_page(lang, target);
            if (!f) f = open_page("en", target);
        }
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
    if (isatty(0) && isatty(1)) pager_view(argc == 2 ? name : "man", 1);
    else                        pager_print();
    return 0;
}
