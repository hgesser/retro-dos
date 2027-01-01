// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// string.h: only for macOS and Linux. That of the system, and the functions known from DOS

#include_next <string.h>
#ifndef RETRODOS_STRING_H
#define RETRODOS_STRING_H
#include <ctype.h>
#include <strings.h>

#define stricmp  strcasecmp
#define strcmpi  strcasecmp
#define strnicmp strncasecmp

static inline char *strupr(char *s)
{
    for (char *p = s; *p; p++) *p = toupper((unsigned char)*p);
    return s;
}

static inline char *strlwr(char *s)
{
    for (char *p = s; *p; p++) *p = tolower((unsigned char)*p);
    return s;
}
#endif
