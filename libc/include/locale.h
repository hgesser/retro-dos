// Retro-DOS, C-Bibliothek
// locale.h: Es gibt nur eine Einstellung, "C"
#pragma once

#define LC_ALL     0
#define LC_COLLATE 1
#define LC_CTYPE   2
#define LC_NUMERIC 4
#define LC_TIME    5

static inline char *setlocale(int, const char *)
{
    return (char *)"C";
}
