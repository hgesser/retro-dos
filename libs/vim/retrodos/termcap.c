// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// termcap.c: what the screen and the keyboard send and understand. Vim asks for it as for
// any other terminal. The keys are made up by mch_inchar(), see keys.h

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <screen.h>
#include "keys.h"

static const struct {
    const char *name, *text;
} strings[] = {
    { "cm", "\033[%i%d;%dH" },                      // move the cursor
    { "cl", "\033[H\033[2J" },  { "ce", "\033[K" }, { "cd", "\033[J" },
    { "cs", "\033[%i%d;%dr" },                      // scroll only these lines
    { "le", "\b" },             { "nd", "\033[C" }, { "up", "\033[A" },
    { "RI", "\033[%dC" },
    { "ve", "\033[?25h" },      { "vi", "\033[?25l" },
    { "me", "\033[0m" },        { "md", "\033[1m" },
    { "mr", "\033[7m" },        { "so", "\033[7m" }, { "se", "\033[27m" },
    { "AF", "\033[3%dm" },      { "AB", "\033[4%dm" }, { "op", "\033[39;49m" },
    // ";*" stands for the modifier keys, if any
    { "ku", KEY_CODE("u") }, { "kd", KEY_CODE("d") },
    { "kl", KEY_CODE("l") }, { "kr", KEY_CODE("r") },
    { "kh", KEY_CODE("h") }, { "@7", KEY_CODE("e") },
    { "kP", KEY_CODE("p") }, { "kN", KEY_CODE("n") },
    { "kI", KEY_CODE("i") }, { "kD", KEY_CODE("x") },
    { "k1", KEY_CODE("1") }, { "k2", KEY_CODE("2") }, { "k3", KEY_CODE("3") },
    { "k4", KEY_CODE("4") }, { "k5", KEY_CODE("5") }, { "k6", KEY_CODE("6") },
    { "k7", KEY_CODE("7") }, { "k8", KEY_CODE("8") }, { "k9", KEY_CODE("9") },
    { "k;", KEY_CODE("0") }, { "F1", KEY_CODE("A") }, { "F2", KEY_CODE("B") },
    { "kb", "\b" },          { "kB", KEY_CODE("t") },
};

int tgetent(char *, const char *name)
{
    // Others have no entry here
    return strcmp(name, "retrodos") == 0 || strcmp(name, "dumb") == 0;
}

char *tgetstr(const char *name, char **)
{
    for (unsigned i = 0; i < sizeof strings / sizeof *strings; i++)
        if (strcmp(strings[i].name, name) == 0) return (char *)strings[i].text;
    return 0;
}

int tgetnum(const char *name)
{
    if (strcmp(name, "li") == 0) return SCREEN_HEIGHT;
    if (strcmp(name, "co") == 0) return SCREEN_WIDTH;
    if (strcmp(name, "Co") == 0) return 16;
    return -1;
}

int tgetflag(const char *name)
{
    // xn: after the last column the cursor waits before it goes to the next line
    return strcmp(name, "xn") == 0 || strcmp(name, "ms") == 0;
}

// Put one or two numbers into the text, the row comes first
char *tgoto(const char *text, int column, int row)
{
    static char buf[64];
    int value[2] = { row, column }, next = 0, first = 0;
    size_t n = 0;
    for (const char *s = text; *s && n < sizeof buf - 12; s++) {
        if (*s != '%') {
            buf[n++] = *s;
        } else if (*++s == 'i') {               // counts from 1
            first = 1;
        } else if (*s == 'd' && next < 2) {
            n += sprintf(buf + n, "%d", value[next++] + first);
        } else if (*s) {
            buf[n++] = *s;
        } else {
            break;
        }
    }
    buf[n] = 0;
    return buf;
}

int tputs(const char *text, int, int (*out)(int))
{
    while (*text) out((unsigned char)*text++);
    return 0;
}
