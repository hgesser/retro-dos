/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Changed for Retro-DOS (December 2026), see README.md */
/*
 * Sprache der Oberfläche, siehe lang.h. Die Tabelle lang_en.inc erzeugt
 * tools/sprache.py beim Bauen aus nc/lang_en.txt.
 */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>

#include "lang.h"
#undef snprintf

int ncn_lang;

static const char *const pairs[][2] = {
#include "lang_en.inc"
#include "lang_en_retrodos.inc"
    { NULL, NULL }
};

#define HSIZE 4096              /* Zweierpotenz, gut doppelt so groß wie die Tabelle */
static unsigned short htab[HSIZE];      /* Nummer des Paars + 1, 0 = frei */
static int hready;

static unsigned
hash (const char *s)
{
    unsigned h = 2166136261u;

    while (*s != '\0')
        h = (h ^ (unsigned char) *s++) * 16777619u;
    return h;
}

static void
build (void)
{
    unsigned i, h;

    for (i = 0; pairs[i][0] != NULL && i < HSIZE / 2; i++)
    {
        for (h = hash (pairs[i][0]) & (HSIZE - 1); htab[h] != 0; h = (h + 1) & (HSIZE - 1))
            ;
        htab[h] = (unsigned short) (i + 1);
    }
    hready = 1;
}

const char *
tr (const char *s)
{
    unsigned h;

    if (ncn_lang == 0 || s == NULL || s[0] == '\0')
        return s;
    if (!hready)
        build ();
    for (h = hash (s) & (HSIZE - 1); htab[h] != 0; h = (h + 1) & (HSIZE - 1))
        if (strcmp (pairs[htab[h] - 1][0], s) == 0)
            return pairs[htab[h] - 1][1];
    return s;
}

int
ncn_snprintf (char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    int n;

    va_start (ap, fmt);
    n = vsnprintf (buf, size, tr (fmt), ap);
    va_end (ap);
    return n;
}

/* Retro-DOS: German after "set LANG=de", otherwise English */
static int
german (void)
{
    const char *e = getenv ("LANG");

    return e != NULL && strnicmp (e, "de", 2) == 0;
}

void
ncn_lang_init (const char *wish)
{
    const char *e = getenv ("NCN_LANG");

    if (e != NULL && e[0] != '\0')
        wish = e;
    if (wish != NULL && wish[0] != '\0')
        ncn_lang = (wish[0] == 'd' || wish[0] == 'D') ? 0 : 1;
    else
        ncn_lang = german () ? 0 : 1;
}
