// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// scanf.c: sscanf, scanf and fscanf with %d %i %u %x %o %f %e %g %c %s %[...] %n

#include <ctype.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Where the characters come from: a string or, with s = 0, a file
struct source {
    const char *s;
    FILE *f;
    int   c, fetched;               // file only: the next character, already read
    long  position;
};

static int peek(struct source *in)
{
    if (in->s) return *in->s ? (uint8_t)*in->s : EOF;
    if (!in->fetched) {
        in->c = fgetc(in->f);
        in->fetched = 1;
    }
    return in->c;
}

static void take(struct source *in)
{
    if (in->s) in->s++;
    else       in->fetched = 0;
    in->position++;
}

static void skip_space(struct source *in)
{
    while (peek(in) != EOF && isspace(peek(in))) take(in);
}

static void store(void *p, int size, long n)
{
    if      (size == 8) *(int64_t *)p = n;
    else if (size == 4) *(int32_t *)p = n;
    else if (size == 2) *(int16_t *)p = n;
    else                *(int8_t *)p  = n;
}

// A long double has 15 bits of exponent and 112 of mantissa. Done by hand, because GCC
// would call a function for it that we do not have
static void store_long_double(void *p, double x)
{
    uint64_t bits, to[2];
    memcpy(&bits, &x, 8);
    uint64_t exponent = bits >> 52 & 0x7FF, mantissa = bits << 12 >> 12;
    if      (exponent == 0x7FF) exponent = 0x7FFF;
    else if (exponent > 0)      exponent += 16383 - 1023;
    else                        mantissa = 0;       // too small, becomes 0
    to[0] = mantissa << 60;
    to[1] = bits >> 63 << 63 | exponent << 48 | mantissa >> 4;
    memcpy(p, to, 16);
}

// Does c belong to [abc], [a-z] or [^abc]?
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

// Collect what can belong to a number. base = 1: with a decimal point
#define NUMBER_MAX 400
struct number {
    char text[NUMBER_MAX];
    int  n, max;
};

static int add(struct source *in, struct number *t)
{
    if (t->n >= t->max) return 0;
    t->text[t->n++] = peek(in);
    take(in);
    return 1;
}

static int digit(int c, int base)
{
    if (c >= '0' && c <= '9') return c - '0' < base;
    return base == 16 && c != EOF && isxdigit(c);
}

static void collect(struct source *in, struct number *t, int base)
{
    int point = base == 1;
    if (point) base = 10;
    if (peek(in) == '+' || peek(in) == '-') add(in, t);
    if (point && peek(in) != EOF && isalpha(peek(in))) {            // inf and nan
        while (peek(in) != EOF && isalpha(peek(in)) && t->n < 9 && add(in, t)) { }
        return;
    }
    if (!point && (base == 0 || base == 16) && peek(in) == '0') {
        if (!add(in, t)) return;
        if ((peek(in) | 0x20) == 'x') {
            add(in, t);
            base = 16;
        } else if (base == 0) {
            base = 8;
        }
    }
    if (base == 0) base = 10;
    while (digit(peek(in), base) && add(in, t)) { }
    if (!point) return;
    if (peek(in) == '.' && add(in, t))
        while (digit(peek(in), base) && add(in, t)) { }
    if ((peek(in) | 0x20) == 'e' && t->n > 0 && add(in, t)) {
        if (peek(in) == '+' || peek(in) == '-') add(in, t);
        while (digit(peek(in), base) && add(in, t)) { }
    }
}

// What does not belong to the number after all goes back. That only works with strings
static int give_back(struct source *in, struct number *t, const char *end)
{
    int used = end - t->text;
    if (in->s) {
        in->s -= t->n - used;
        in->position -= t->n - used;
    }
    return used > 0;
}

static int scan(struct source *in, const char *f, va_list args)
{
    int count = 0;
    for (; *f; f++) {
        if (isspace(*f)) {
            skip_space(in);
            continue;
        }
        if (*f != '%') {
            if (peek(in) == EOF && count == 0) return EOF;
            if (peek(in) != (uint8_t)*f) break;
            take(in);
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
        else if (*f == 'L')                  { size = 16; f++; }

        if (*f == 'n') {
            if (!skip) store(va_arg(args, void *), size, in->position);
            continue;
        }
        if (*f != 'c' && *f != '[') skip_space(in);
        if (*f == '%') {
            if (peek(in) != '%') break;
            take(in);
            continue;
        }
        if (peek(in) == EOF) {              // end of input
            if (count == 0) count = EOF;
            break;
        }

        struct number t;
        t.n = 0;
        t.max = width > 0 && width < NUMBER_MAX - 1 ? width : NUMBER_MAX - 1;
        if (*f && strchr("diuxXop", *f)) {
            char *end;
            int base = *f == 'i' ? 0 : *f == 'o' ? 8
                     : *f == 'd' || *f == 'u' ? 10 : 16;
            collect(in, &t, base);
            t.text[t.n] = 0;
            long n = *f == 'd' || *f == 'i' ? strtol(t.text, &end, base)
                                            : (long)strtoul(t.text, &end, base);
            if (!give_back(in, &t, end)) break;
            if (skip) continue;
            store(va_arg(args, void *), *f == 'p' ? 8 : size, n);
            count++;
        } else if (*f && strchr("aAfFeEgG", *f)) {
            char *end;
            collect(in, &t, 1);
            t.text[t.n] = 0;
            double x = strtod(t.text, &end);
            if (!give_back(in, &t, end)) break;
            if (skip) continue;
            if      (size == 16) store_long_double(va_arg(args, void *), x);
            else if (size == 8)  *va_arg(args, double *) = x;
            else                 *va_arg(args, float *) = (float)x;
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
            while (n < max && peek(in) != EOF
                   && (kind == 'c' || (kind == 's' && !isspace(peek(in)))
                       || (kind == '[' && in_set(set, set_end, peek(in))))) {
                if (dst) dst[n] = peek(in);
                take(in);
                n++;
            }
            if (n == 0 || (kind == 'c' && n < max)) break;
            if (dst && kind != 'c') dst[n] = 0;
            if (!skip) count++;
        } else {
            break;
        }
    }
    return count;
}

int vsscanf(const char *s, const char *format, va_list args)
{
    struct source in = { .s = s };
    return scan(&in, format, args);
}

int vfscanf(FILE *f, const char *format, va_list args)
{
    struct source in = { .f = f };
    int count = scan(&in, format, args);
    if (in.fetched && in.c != EOF) ungetc(in.c, f);
    return count;
}

int vscanf(const char *format, va_list args) { return vfscanf(stdin, format, args); }

int sscanf(const char *s, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vsscanf(s, format, args);
    va_end(args);
    return count;
}

int fscanf(FILE *f, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vfscanf(f, format, args);
    va_end(args);
    return count;
}

int scanf(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int count = vfscanf(stdin, format, args);
    va_end(args);
    return count;
}
