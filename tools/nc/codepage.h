/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Umwandlung zwischen UTF-8 (so liefert libsmb2 Dateinamen) und der
 * DOS-Codepage des Bildschirms (437 USA, 850 Westeuropa).
 */
#ifndef DOS_SMB_CODEPAGE_H
#define DOS_SMB_CODEPAGE_H

#include <stddef.h>

/* Aktive Codepage ermitteln (DOS: INT 21h/6601h). Standard: 850. */
void cp_init(void);
int cp_active(void);

/* UTF-8 -> DOS-Codepage. Nicht darstellbare Zeichen werden zu '?'. */
void cp_from_utf8(const char *in, char *out, size_t outsize);

/* DOS-Codepage -> UTF-8 (für Eingaben wie Pfade auf der Kommandozeile). */
void cp_to_utf8(const char *in, char *out, size_t outsize);

/* Einzelne Zeichen (lange Dateinamen stehen als UCS-2 auf der Platte).
 * cp_from_ucs: -1, wenn die Codepage das Zeichen nicht kennt. */
int cp_from_ucs(unsigned c);
unsigned cp_to_ucs(unsigned char b);
unsigned cp437_to_ucs(unsigned char b);

/* 0, wenn DOS eine Codepage meldet, für die es hier keine Tabelle gibt:
 * Dann sind nur ASCII-Zeichen sicher umsetzbar. */
int cp_exact(void);

/* Codepage fest wählen (437 oder 850), ohne DOS zu fragen (Tests). */
void cp_select(int cp);

#endif
