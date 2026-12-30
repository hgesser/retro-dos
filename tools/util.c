// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// util.c: helper functions for programs that process text

#include <libintl.h>
#include "util.h"

static int length(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

void out(const char *s)
{
    bdos_call3(0x40, HANDLE_OUT, (uint64_t)s, length(s));
}

void out_err(const char *s)
{
    bdos_call3(0x40, HANDLE_ERR, (uint64_t)s, length(s));
}

void message(const char *s)
{
    out_err(s);
    out_err("\r\n");
}

const char *word(char *dst, int size, const char *s)
{
    int quoted = 0, n = 0;
    while (*s == ' ') s++;
    for (; *s && (quoted || *s != ' '); s++) {
        if (*s == '"') quoted = !quoted;
        else if (n < size - 1) dst[n++] = *s;
    }
    dst[n] = 0;
    while (*s == ' ') s++;
    return s;
}

char lower(char c)
{
    if (c >= 'A' && c <= 'Z') return c + ('a' - 'A');
    if ((uint8_t)c == 0x8E) return (char)0x84;      // Ä -> ä
    if ((uint8_t)c == 0x99) return (char)0x94;      // Ö -> ö
    if ((uint8_t)c == 0x9A) return (char)0x81;      // Ü -> ü
    return c;
}

int equal(const char *a, const char *b)
{
    for (;; a++, b++) {
        if (lower(*a) != lower(*b)) return 0;
        if (*a == 0) return 1;
    }
}

void out_num(unsigned n)
{
    char buf[12];
    char *p = &buf[11];
    *p = 0;
    do {
        *--p = '0' + n % 10;
        n /= 10;
    } while (n > 0);
    out(p);
}

int64_t open_input(const char *program, const char *name)
{
    if (*name == 0) return HANDLE_IN;
    int64_t handle = bdos_call2(0x3D, (uint64_t)name, OPEN_READ);
    if (handle < 0) {
        out_err(program);
        out_err(": ");
        out_err(name);
        out_err(": ");
        message(handle == ERR_ACCESS ? _("Access denied") : _("File not found"));
    }
    return handle;
}

void reader_start(struct reader *r, int64_t handle)
{
    r->handle = handle;
    r->pos = r->size = 0;
}

int read_char(struct reader *r)
{
    if (r->size < 0) return -1;
    if (r->pos == r->size) {
        int64_t n = bdos_call3(0x3F, r->handle, (uint64_t)r->buf,
                               sizeof r->buf);
        r->pos = 0;
        r->size = n > 0 ? n : -1;
        if (n <= 0) return -1;
    }
    uint8_t c = r->buf[r->pos++];
    if (c == CTRL_Z) {                  // end of text, the rest does not count
        r->size = -1;
        return -1;
    }
    return c;
}

int read_text_line(struct reader *r, char *line, int size)
{
    int n = 0, any = 0, c;
    while (n < size - 1 && (c = read_char(r)) >= 0) {
        any = 1;
        if (c == '\n') break;
        if (c != '\r') line[n++] = c;
    }
    line[n] = 0;
    return any ? n : -1;
}
