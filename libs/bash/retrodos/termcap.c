/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   termcap.c: what the screen can do, for the line editor of Bash. There is only one kind of
   screen, see kernel/console.c, and the terminals at the serial port and behind ssh know the
   same sequences */
#include "unix.h"
#include <screen.h>
#include <stdio.h>
#include <string.h>

static const struct { char name[3]; const char *text; } strings[] = {
    { "cr", "\r" },       { "le", "\b" },       { "up", "\033[A" },  { "nd", "\033[C" },
    { "ho", "\033[H" },   { "cl", "\033[H\033[J" },
    { "ce", "\033[K" },   { "cd", "\033[J" },   { "so", "\033[7m" }, { "se", "\033[0m" },
    { "ku", "\033[A" },   { "kd", "\033[B" },   { "kr", "\033[C" },  { "kl", "\033[D" },
    { "kh", "\033[1~" },  { "@7", "\033[4~" },  { "kD", "\033[3~" }, { "kI", "\033[2~" },
    { "kP", "\033[5~" },  { "kN", "\033[6~" },
};

int tgetent(char *, const char *)
{
    return 1;
}

/* After the last column the cursor waits for another character before it goes on */
int tgetflag(const char *name)
{
    return strcmp(name, "am") == 0 || strcmp(name, "xn") == 0;
}

int tgetnum(const char *name)
{
    return strcmp(name, "co") == 0 ? SCREEN_WIDTH : strcmp(name, "li") == 0 ? SCREEN_HEIGHT : -1;
}

char *tgetstr(const char *name, char **)
{
    for (size_t i = 0; i < sizeof strings / sizeof *strings; i++)
        if (strcmp(strings[i].name, name) == 0) return (char *)strings[i].text;
    return 0;
}

int tputs(const char *s, int, int (*put)(int))
{
    while (s && *s) put(*s++);
    return 0;
}

/* Only for inserting and deleting characters, which the screen cannot do */
char *tgoto(const char *, int, int)
{
    return "";
}
