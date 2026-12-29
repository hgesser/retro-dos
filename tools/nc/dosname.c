/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Kurze DOS-Namen (8.3) fuer lange Dateinamen, so wie Windows sie bildet:
 * "Rechnung 2023-01.pdf" -> "RECHNU~1.PDF". Gebraucht wird das beim Kopieren
 * von einer Freigabe auf ein Laufwerk ohne lange Namen: DOS selbst schneidet
 * nur ab ("RECHNUNG.PDF"), und zwei verschiedene lange Namen landen dann in
 * derselben Datei.
 *
 * Ohne DOS-Abhaengigkeit, damit es auch auf dem Bausystem getestet werden kann
 * (tests/host/test_dosname.c).
 */
#include <string.h>

#include "ncn.h"

/* Zeichen, das DOS in einem kurzen Namen speichert? Kleinbuchstaben gelten
 * (DOS wandelt sie selbst um), ebenso alles ab 0x80 (Umlaute der Codepage).
 * Leerzeichen kann DOS zwar speichern, aber kaum ein Programm kann solche
 * Namen oeffnen; sie gelten hier deshalb als ungueltig. */
static int
valid_char (int c)
{
    c &= 0xFF;
    if (c >= 0x80)
        return 1;
    if (c <= ' ' || c == 0x7F)
        return 0;
    return strchr ("\"*+,./:;<=>?[\\]|", c) == NULL;
}

static int
upper (int c)
{
    c &= 0xFF;
    return (c >= 'a' && c <= 'z') ? c - 32 : c;
}

/* Passt der Name so, wie er ist, in das 8.3-Schema von DOS? */
int
dos_valid_83 (const char *name)
{
    const char *dot = strchr (name, '.');
    size_t stem = dot != NULL ? (size_t) (dot - name) : strlen (name);
    size_t ext = dot != NULL ? strlen (dot + 1) : 0, i;

    if (stem < 1 || stem > 8 || ext > 3)
        return 0;
    if (dot != NULL && ext == 0)
        return 0;               /* "NAME." speichert DOS als "NAME" */
    for (i = 0; i < stem; i++)
        if (!valid_char (name[i]))
            return 0;
    for (i = 0; i < ext; i++)
        if (!valid_char (dot[1 + i]))      /* auch ein zweiter Punkt faellt hier durch */
            return 0;
    return 1;
}

/* Kurzer Name Nummer n (ab 1) zu einem beliebigen Namen:
 *  - Stamm: der Teil vor dem LETZTEN Punkt; Leerzeichen und Punkte entfallen
 *    (wie bei Windows), andere ungueltige Zeichen werden zu '_'
 *  - Endung: die ersten drei gueltigen Zeichen nach dem letzten Punkt
 *  - alles in Grossbuchstaben; "~n" am Ende des Stamms, der dafuer auf
 *    6, 5, 4 ... Zeichen gekuerzt wird (n hoechstens 999999)
 * Das Ergebnis ist immer ein gueltiger 8.3-Name. */
void
dos_83_alias (const char *name, int n, char out[13])
{
    char stem[9], ext[4], num[8];
    const char *p = name, *dot;
    size_t ns = 0, ne = 0, nn = 0, keep, i;

    if (n < 1)
        n = 1;
    if (n > 999999)
        n = 999999;
    while (*p == '.' || *p == ' ')          /* ".profile" hat keinen leeren Stamm */
        p++;
    dot = strrchr (p, '.');
    for (; *p && p != dot; p++)
    {
        if (*p == ' ' || *p == '.')
            continue;
        if (ns < 8)
            stem[ns++] = (char) (valid_char (*p) ? upper (*p) : '_');
    }
    if (dot != NULL)
        for (p = dot + 1; *p && ne < 3; p++)
            if (valid_char (*p))
                ext[ne++] = (char) upper (*p);
    if (ns == 0)
        stem[ns++] = '_';

    /* Ziffern von n, niederwertige zuerst */
    do
    {
        num[nn++] = (char) ('0' + n % 10);
        n /= 10;
    }
    while (n > 0);
    keep = 8 - 1 - nn;                      /* Platz fuer den Stamm vor "~n" */
    if (ns > keep)
        ns = keep;

    memcpy (out, stem, ns);
    i = ns;
    out[i++] = '~';
    while (nn > 0)
        out[i++] = num[--nn];
    if (ne > 0)
    {
        out[i++] = '.';
        memcpy (out + i, ext, ne);
        i += ne;
    }
    out[i] = '\0';
}
