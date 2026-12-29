/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Zeichensätze: UTF-8 (so liefert der Server Dateinamen) <-> DOS-Codepage des
 * Bildschirms (437 USA, 850 Westeuropa). Tabellen in codepage_tables.h,
 * erzeugt von tools/gen-codepages.py.
 */
#include <string.h>

#include "codepage.h"
#include "codepage_tables.h"


static const unsigned short *table = cp437_high;
static int active = 437;
static int exact = 1;           /* die Tabelle gehört wirklich zur Codepage von DOS */

void cp_init(void)
{
        /* Retro-DOS: immer 437 */
}

int cp_active(void)
{
        return active;
}

/* Ein Zeichen aus UTF-8. Alles, was nicht gültiges UTF-8 ist, wird zu
 * U+FFFD (wird als '?' angezeigt): auch überlange Formen (C0 AE wäre sonst
 * ein '.', C0 AF ein '/'), Ersatzzeichen-Hälften und Werte über 10FFFF.
 * Ein Server könnte sonst einen Namen schicken, der roh harmlos aussieht und
 * umgesetzt "../" enthält. */
static unsigned long next_utf8(const unsigned char **pp)
{
        static const unsigned long min[4] = { 0, 0x80, 0x800, 0x10000 };
        const unsigned char *p = *pp;
        unsigned long c = *p++;
        int extra = 0, need;

        if (c >= 0xf8) {
                *pp = p;
                return 0xfffd;
        }
        if (c >= 0xf0) {
                c &= 0x07;
                extra = 3;
        } else if (c >= 0xe0) {
                c &= 0x0f;
                extra = 2;
        } else if (c >= 0xc0) {
                c &= 0x1f;
                extra = 1;
        } else if (c >= 0x80) {
                *pp = p;
                return 0xfffd; /* einzelnes Folgebyte */
        }
        need = extra;
        while (extra-- > 0) {
                if ((*p & 0xc0) != 0x80) {
                        *pp = p;
                        return 0xfffd;
                }
                c = (c << 6) | (*p++ & 0x3f);
        }
        *pp = p;
        if (c < min[need] || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff)) {
                return 0xfffd;
        }
        return c;
}

void cp_from_utf8(const char *in, char *out, size_t outsize)
{
        const unsigned char *p = (const unsigned char *)in;
        size_t n = 0;

        if (outsize == 0) {
                return;
        }
        if (table == NULL) {
                strncpy(out, in, outsize - 1);
                out[outsize - 1] = '\0';
                return;
        }
        while (*p && n + 1 < outsize) {
                unsigned long c = next_utf8(&p);
                char b = '?';

                if (c < 0x80) {
                        b = (char)c;
                } else {
                        int i;

                        for (i = 0; i < 128; i++) {
                                if (table[i] == c) {
                                        b = (char)(0x80 + i);
                                        break;
                                }
                        }
                }
                out[n++] = b;
        }
        out[n] = '\0';
}

void cp_to_utf8(const char *in, char *out, size_t outsize)
{
        const unsigned char *p = (const unsigned char *)in;
        size_t n = 0;

        if (outsize == 0) {
                return;
        }
        if (table == NULL) {
                strncpy(out, in, outsize - 1);
                out[outsize - 1] = '\0';
                return;
        }
        for (; *p; p++) {
                unsigned long c = *p < 0x80 ? *p : table[*p - 0x80];

                if (c < 0x80) {
                        if (n + 1 >= outsize) break;
                        out[n++] = (char)c;
                } else if (c < 0x800) {
                        if (n + 2 >= outsize) break;
                        out[n++] = (char)(0xc0 | (c >> 6));
                        out[n++] = (char)(0x80 | (c & 0x3f));
                } else {
                        if (n + 3 >= outsize) break;
                        out[n++] = (char)(0xe0 | (c >> 12));
                        out[n++] = (char)(0x80 | ((c >> 6) & 0x3f));
                        out[n++] = (char)(0x80 | (c & 0x3f));
                }
        }
        out[n] = '\0';
}

int cp_exact(void)
{
        return exact;
}

void cp_select(int cp)
{
        exact = 1;
        if (cp == 437) {
                table = cp437_high;
                active = 437;
        } else {
                table = cp850_high;
                active = 850;
        }
}

/* Ohne Tabelle (Testbau vor cp_select) gilt Codepage 850 */
static const unsigned short *high(void)
{
        return table != NULL ? table : cp850_high;
}

int cp_from_ucs(unsigned c)
{
        const unsigned short *t = high();
        int i;

        if (c < 0x80) {
                return (int)c;
        }
        if (!exact) {
                return -1;
        }
        for (i = 0; i < 128; i++) {
                if (t[i] == c) {
                        return 0x80 + i;
                }
        }
        return -1;
}

unsigned cp_to_ucs(unsigned char b)
{
        return b < 0x80 ? b : high()[b - 0x80];
}

/* Zeichen aus Codepage 437, unabhängig von der eingestellten Codepage
 * (ZIP-Namen ohne UTF-8-Kennung sind laut Format CP437) */
unsigned cp437_to_ucs(unsigned char b)
{
        return b < 0x80 ? b : cp437_high[b - 0x80];
}
