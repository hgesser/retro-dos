// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// getline.c: read lines of any length

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>

ssize_t getdelim(char **line, size_t *size, int end, FILE *f)
{
    size_t n = 0;
    int c;
    if (!line || !size) {
        errno = EINVAL;
        return -1;
    }
    if (!*line) *size = 0;
    while ((c = fgetc(f)) != EOF) {
        if (n + 2 > *size) {
            size_t more = *size ? *size * 2 : 128;
            char *bigger = realloc(*line, more);
            if (!bigger) return -1;
            *line = bigger;
            *size = more;
        }
        (*line)[n++] = c;
        if (c == end) break;
    }
    if (n == 0) return -1;
    (*line)[n] = 0;
    return n;
}

ssize_t getline(char **line, size_t *size, FILE *f)
{
    return getdelim(line, size, '\n', f);
}
