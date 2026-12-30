// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// nls.c: dates, numbers and answers in the way of the language

#include <nls.h>
#include <string.h>

// The translation shows the same day the way the language writes it. So the
// order and the separators follow from it
static const char *sample(void)
{
    // TRANSLATORS: the same date in your notation, with these three numbers
    return _("2026-12-29");
}

static char *digits(char *dst, int n, int count)
{
    for (int i = count - 1; i >= 0; i--, n /= 10)
        dst[i] = '0' + n % 10;
    return dst + count;
}

char *nls_date(char *buf, int year, int month, int day)
{
    char *dst = buf;
    for (const char *s = sample(); *s && dst - buf < 10; ) {
        if      (strncmp(s, "2026", 4) == 0) { dst = digits(dst, year, 4);  s += 4; }
        else if (strncmp(s, "12", 2) == 0)   { dst = digits(dst, month, 2); s += 2; }
        else if (strncmp(s, "29", 2) == 0)   { dst = digits(dst, day, 2);   s += 2; }
        else *dst++ = *s++;
    }
    *dst = 0;
    return buf;
}

void nls_date_order(int value[3], char first)
{
    int a = value[0], b = value[1], c = value[2];
    if (first == 0) {
        const char *s = sample();
        first = strncmp(s, "2026", 4) == 0 ? 'y'
              : strncmp(s, "12", 2) == 0   ? 'm' : 'd';
    }
    if (first == 'd')      { value[0] = c; value[2] = a; }
    else if (first == 'm') { value[0] = c; value[1] = a; value[2] = b; }
}

static const char *number(void)
{
    // TRANSLATORS: the same number with your separators
    return _("1,234.5");
}

char nls_thousands(void)
{
    return number()[1];
}

char nls_decimal(void)
{
    return number()[5];
}

char nls_answer(int key)
{
    static const char meaning[] = "ynas";
    // TRANSLATORS: keys for yes, no, all and skip all, in this order. They must
    // match the questions
    const char *keys = _("ynas");
    if (key >= 'A' && key <= 'Z') key |= 0x20;
    for (int i = 0; i < 4 && keys[i]; i++)
        if (keys[i] == key) return meaning[i];
    return 0;
}
