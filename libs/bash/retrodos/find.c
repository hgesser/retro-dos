/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   find.c: the parts of our layer that need the headers of Bash */

#include "config.h"
#include "shell.h"
#include "findcmd.h"

/* A program in PATH, for the first line of scripts */
char *bash_search (const char *name)
{
    return find_user_command (name);
}

/* \r\n becomes \n. Returns the new length */
size_t bash_strip_cr (char *s, size_t n)
{
    size_t to = 0;
    for (size_t i = 0; i < n; i++)
        if (s[i] != '\r' || i + 1 == n || s[i + 1] != '\n') s[to++] = s[i];
    s[to] = 0;
    return to;
}
