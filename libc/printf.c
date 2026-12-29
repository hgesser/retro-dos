// Retro-DOS, C-Bibliothek
// printf.c: formatierte Ausgabe, ohne Gleitkommazahlen

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Ziel der Ausgabe: eine Datei oder ein Puffer
struct target {
    FILE  *file;
    char  *buf;
    size_t size;            // Platz im Puffer
    size_t count;           // so viele Zeichen wären es
    int    failed;
    char   part[128];       // Stück für die Datei
    int    part_len;
};

static void send_part(struct target *t)
{
    if (t->part_len > 0
        && fwrite(t->part, 1, t->part_len, t->file) != (size_t)t->part_len)
        t->failed = 1;
    t->part_len = 0;
}

static void emit(struct target *t, char c)
{
    if (t->file) {
        if (t->part_len == sizeof t->part) send_part(t);
        t->part[t->part_len++] = c;
    } else if (t->count + 1 < t->size) {
        t->buf[t->count] = c;
    }
    t->count++;
}

static void repeat(struct target *t, char c, int n)
{
    while (n-- > 0) emit(t, c);
}

// Größe eines Parameters: hh, h, nichts, l, ll, z, j, t
static int read_size(const char **format)
{
    const char *f = *format;
    int size = 4;
    if      (f[0] == 'h' && f[1] == 'h') { size = 1; f += 2; }
    else if (f[0] == 'h')                { size = 2; f++; }
    else if (f[0] == 'l' && f[1] == 'l') { size = 8; f += 2; }
    else if (*f && strchr("lzjt", *f))   { size = 8; f++; }
    *format = f;
    return size;
}

static void format_all(struct target *t, const char *f, va_list args)
{
    for (; *f; f++) {
        if (*f != '%') {
            emit(t, *f);
            continue;
        }
        const char *start = f++;

        int left = 0, zero = 0, alt = 0;
        char sign = 0;
        for (;; f++) {
            if      (*f == '-') left = 1;
            else if (*f == '0') zero = 1;
            else if (*f == '#') alt = 1;
            else if (*f == '+') sign = '+';
            else if (*f == ' ') sign = sign ? sign : ' ';
            else break;
        }
        int width = 0, precision = -1;
        if (*f == '*') {
            width = va_arg(args, int);
            if (width < 0) {
                left = 1;
                width = -width;
            }
            f++;
        } else {
            while (isdigit(*f)) width = width * 10 + *f++ - '0';
        }
        if (*f == '.') {
            f++;
            precision = 0;
            if (*f == '*') {
                precision = va_arg(args, int);
                f++;
            } else {
                while (isdigit(*f)) precision = precision * 10 + *f++ - '0';
            }
        }
        int size = read_size(&f);

        char digits[72], prefix[3] = "";
        const char *text = digits;
        int len, zeros = 0, base = 10;

        switch (*f) {
            case '%':
                emit(t, '%');
                continue;
            case 'c':
                digits[0] = va_arg(args, int);
                len = 1;
                break;
            case 's':
                text = va_arg(args, const char *);
                if (!text) text = "(null)";
                len = 0;
                while ((precision < 0 || len < precision) && text[len]) len++;
                break;
            case 'n':
                *va_arg(args, int *) = t->count;
                continue;
            case 'd':
            case 'i':
            case 'u':
            case 'o':
            case 'x':
            case 'X':
            case 'p': {
                uint64_t n;
                if (*f == 'p') {
                    n = (uint64_t)va_arg(args, void *);
                    alt = 1;
                } else {
                    n = size == 8 ? va_arg(args, uint64_t)
                                  : va_arg(args, uint32_t);
                }
                if (*f == 'd' || *f == 'i') {
                    int64_t s = size == 8 ? (int64_t)n : size == 4 ? (int32_t)n
                              : size == 2 ? (int16_t)n : (int8_t)n;
                    if (s < 0) sign = '-';
                    n = s < 0 ? -(uint64_t)s : (uint64_t)s;
                    prefix[0] = sign;
                    prefix[1] = 0;
                } else {
                    if (size == 2) n = (uint16_t)n;
                    if (size == 1) n = (uint8_t)n;
                    if (*f == 'o') base = 8;
                    if (*f == 'x' || *f == 'X' || *f == 'p') base = 16;
                    if (alt && base == 16 && (n || *f == 'p'))
                        strcpy(prefix, *f == 'X' ? "0X" : "0x");
                }
                ultoa(n, digits, base);
                if (*f == 'X') strupr(digits);
                len = n == 0 && precision == 0 ? 0 : strlen(digits);
                if (precision > len) zeros = precision - len;
                if (alt && base == 8 && zeros == 0 && (n || len == 0))
                    zeros = 1;
                if (zero && !left && precision < 0)
                    zeros = width - len - (int)strlen(prefix);
                if (zeros < 0) zeros = 0;
                break;
            }
            default:                        // kennen wir nicht: so ausgeben
                while (start < f) emit(t, *start++);
                if (*f == 0) return;
                emit(t, *f);
                continue;
        }

        int fill = width - (int)strlen(prefix) - zeros - len;
        if (!left) repeat(t, ' ', fill);
        for (const char *p = prefix; *p; p++) emit(t, *p);
        repeat(t, '0', zeros);
        for (int i = 0; i < len; i++) emit(t, text[i]);
        if (left) repeat(t, ' ', fill);
    }
}

int vfprintf(FILE *f, const char *format, va_list args)
{
    struct target t;
    t.file = f;
    t.count = 0;
    t.failed = t.part_len = 0;
    format_all(&t, format, args);
    send_part(&t);
    return t.failed ? -1 : (int)t.count;
}

int vsnprintf(char *buf, size_t size, const char *format, va_list args)
{
    struct target t;
    t.file = 0;
    t.buf = buf;
    t.size = size;
    t.count = 0;
    format_all(&t, format, args);
    if (size > 0) buf[t.count < size ? t.count : size - 1] = 0;
    return t.count;
}

int vsprintf(char *buf, const char *format, va_list args)
{
    return vsnprintf(buf, SIZE_MAX, format, args);
}

int vprintf(const char *format, va_list args)
{
    return vfprintf(stdout, format, args);
}

int printf(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vfprintf(stdout, format, args);
    va_end(args);
    return n;
}

int fprintf(FILE *f, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vfprintf(f, format, args);
    va_end(args);
    return n;
}

int sprintf(char *buf, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vsprintf(buf, format, args);
    va_end(args);
    return n;
}

int snprintf(char *buf, size_t size, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int n = vsnprintf(buf, size, format, args);
    va_end(args);
    return n;
}
