// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// libgen.c: parts of a path

#include <libgen.h>

static int is_separator(char c) { return c == '/' || c == '\\'; }

// Without the drive and without separators at the end
static char *start_and_end(char *path, char **end)
{
    char *s = path;
    if (*s && s[1] == ':') s += 2;
    *end = s;
    while (**end) ++*end;
    while (*end > s + 1 && is_separator((*end)[-1])) --*end;
    return s;
}

char *basename(char *path)
{
    if (!path || !*path) return (char *)".";
    char *end, *s = start_and_end(path, &end), *name = s;
    if (s == end) return path;              // only a drive
    *end = 0;
    for (; *s; s++)
        if (is_separator(*s) && s[1]) name = s + 1;
    return name;
}

char *dirname(char *path)
{
    if (!path || !*path) return (char *)".";
    char *end, *s = start_and_end(path, &end);
    while (end > s && !is_separator(end[-1])) end--;
    while (end > s + 1 && is_separator(end[-1])) end--;
    if (end == s && s == path) return (char *)".";
    *end = 0;
    return path;
}
