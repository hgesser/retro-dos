// Retro-DOS, C-Bibliothek
// wchar.h: In CP437 ist jedes Zeichen ein Byte. Ein wchar_t enthält genau
// dieses Byte, kein Unicode
#pragma once
#include <stddef.h>

typedef unsigned wint_t;
typedef struct { int unused; } mbstate_t;
#define WEOF ((wint_t)-1)

size_t mbrtowc(wchar_t *dst, const char *s, size_t n, mbstate_t *state);
int    wcwidth(wchar_t c);
