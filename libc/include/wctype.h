// Retro-DOS, C-Bibliothek
// wctype.h: Art eines Zeichens. Anders als in ctype.h zählt bei iswprint und
// iswgraph der ganze Zeichensatz, also auch Umlaute
#pragma once
#include <wchar.h>

typedef int wctype_t;

int iswalnum(wint_t c);
int iswalpha(wint_t c);
int iswblank(wint_t c);
int iswcntrl(wint_t c);
int iswdigit(wint_t c);
int iswgraph(wint_t c);
int iswlower(wint_t c);
int iswprint(wint_t c);
int iswpunct(wint_t c);
int iswspace(wint_t c);
int iswupper(wint_t c);
int iswxdigit(wint_t c);

wint_t   towlower(wint_t c);
wint_t   towupper(wint_t c);
wctype_t wctype(const char *name);          // "alpha", "digit" und so weiter
int      iswctype(wint_t c, wctype_t type);
