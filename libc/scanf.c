// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// scanf.c: sscanf with %d %i %u %x %o %f %e %g %c %s %[...] %n

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void store(void *p, int size, long n)
{
    if      (size == 8) *(int64_t *)p = n;
    else if (size == 4) *(int32_t *)p = n;
    else if (size == 2) *(int16_t *)p = n;
    else                *(int8_t *)p  = n;
}

// Does c belong to [abc], [a-z] or [^abc]? set then points past the bracket
static int in_set(const char *set, const char *end, char c)
{
    int invert = *set == '^', found = 0;
    for (set += invert; set < end; set++) {
        if (set + 2 < end && set[1] == '-') {
            if (c >= set[0] && c <= set[2]) found = 1;
            set += 2;
        } else if (*set == c) {
            found = 1;
        }
    }
    return found != invert;
}

int sscanf(const char *s, const char *f, ...)
{
    const char *begin = s;
    int count = 0;
    va_list args;
    va_start(args, f);

    for (; *f; f++) {
        if (isspace(*f)) {
            while (isspace(*s)) s++;
            continue;
        }
        if (*f != '%') {
            if (*s != *f) break;
            s++;
            continue;
        }
        f++;
        int skip = *f == '*', width = 0, size = 4;
        if (skip) f++;
        while (isdigit(*f)) width = width * 10 + *f++ - '0';
        if      (f[0] == 'h' && f[1] == 'h') { size = 1; f += 2; }
        else if (f[0] == 'h')                { size = 2; f++; }
        else if (f[0] == 'l' && f[1] == 'l') { size = 8; f += 2; }
        else if (*f && strchr("lzjt", *f))   { size = 8; f++; }

        if (*f == 'n') {
            if (!skip) store(va_arg(args, void *), size, s - begin);
            continue;
        }
        if (*f != 'c' && *f != '[' && *f != '%')
            while (isspace(*s)) s++;
        if (*f == '%') {
            if (*s != '%') break;
            s++;
            continue;
        }
        if (*s == 0) {                      // end of input
            if (count == 0) count = EOF;
            break;
        }

        if (*f && strchr("diuxXop", *f)) {
            char number[72], *end;
            int max = width > 0 && width < 71 ? width : 71;
            strncpy(number, s, max);
            number[max] = 0;
            int base = *f == 'i' ? 0 : *f == 'o' ? 8
                     : *f == 'd' || *f == 'u' ? 10 : 16;
            long n = *f == 'd' || *f == 'i' ? strtol(number, &end, base)
                                            : (long)strtoul(number, &end, base);
            if (end == number) break;
            s += end - number;
            if (skip) continue;
            store(va_arg(args, void *), *f == 'p' ? 8 : size, n);
            count++;
        } else if (*f && strchr("feEgG", *f)) {
            char number[128], *end;
            int max = width > 0 && width < 127 ? width : 127;
            strncpy(number, s, max);
            number[max] = 0;
            double x = strtod(number, &end);
            if (end == number) break;
            s += end - number;
            if (skip) continue;
            if (size == 8) *va_arg(args, double *) = x;
            else           *va_arg(args, float *) = (float)x;
            count++;
        } else if (*f == 'c' || *f == 's' || *f == '[') {
            const char *set = f + 1, *set_end = set;
            char kind = *f;
            if (kind == '[') {
                if (*set_end == '^') set_end++;
                if (*set_end == ']') set_end++;     // []abc] contains ]
                while (*set_end && *set_end != ']') set_end++;
                if (*set_end == 0) break;
                f = set_end;
            }
            char *dst = skip ? 0 : va_arg(args, char *);
            int n = 0, max = width > 0 ? width : kind == 'c' ? 1 : INT32_MAX;
            while (n < max && s[n]
                   && (kind == 'c' || (kind == 's' && !isspace(s[n]))
                       || (kind == '[' && in_set(set, set_end, s[n])))) {
                if (dst) dst[n] = s[n];
                n++;
            }
            if (n == 0 || (kind == 'c' && n < max)) break;
            if (dst && kind != 'c') dst[n] = 0;
            s += n;
            if (!skip) count++;
        } else {
            break;
        }
    }
    va_end(args);
    return count;
}
