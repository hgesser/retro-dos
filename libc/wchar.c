// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// wchar.c: characters as wchar_t, see wchar.h

#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <wctype.h>

int mbtowc(wchar_t *dst, const char *s, size_t n)
{
    if (!s) return 0;                       // there is no state
    if (n == 0) return -1;
    if (dst) *dst = (unsigned char)*s;
    return *s != 0;
}

size_t mbrtowc(wchar_t *dst, const char *s, size_t n, mbstate_t *)
{
    return !s ? 0 : n == 0 ? (size_t)-2 : (size_t)mbtowc(dst, s, n);
}

int wcwidth(wchar_t c)
{
    return c == 0 ? 0 : iswprint(c) ? 1 : -1;
}

// ctype.h only knows ASCII, nothing above that belongs to a class
#define CLASS(name) \
    int isw##name(wint_t c) { return c < 128 && is##name(c); }
CLASS(alnum) CLASS(alpha) CLASS(blank) CLASS(cntrl) CLASS(digit)
CLASS(lower) CLASS(punct) CLASS(space) CLASS(upper) CLASS(xdigit)

int iswprint(wint_t c)
{
    return c >= 32 && c != 127 && c < 256;
}

int iswgraph(wint_t c)
{
    return c != 32 && iswprint(c);
}

wint_t towlower(wint_t c)
{
    return c < 128 ? (wint_t)tolower(c) : c;
}

wint_t towupper(wint_t c)
{
    return c < 128 ? (wint_t)toupper(c) : c;
}

static const struct {
    const char *name;
    int (*test)(wint_t c);
} classes[] = {
    { "alnum", iswalnum }, { "alpha", iswalpha }, { "blank", iswblank },
    { "cntrl", iswcntrl }, { "digit", iswdigit }, { "graph", iswgraph },
    { "lower", iswlower }, { "print", iswprint }, { "punct", iswpunct },
    { "space", iswspace }, { "upper", iswupper }, { "xdigit", iswxdigit },
};
#define CLASSES (int)(sizeof classes / sizeof classes[0])

wctype_t wctype(const char *name)
{
    for (int i = 0; i < CLASSES; i++)
        if (strcmp(name, classes[i].name) == 0) return i + 1;
    return 0;
}

int iswctype(wint_t c, wctype_t type)
{
    return type > 0 && type <= CLASSES && classes[type - 1].test(c);
}
