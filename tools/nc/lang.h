/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Sprache der Oberfläche: Deutsch oder Englisch.
 *
 * Im Quelltext stehen die deutschen Texte. Die englischen stehen in
 * nc/lang_en.txt, je deutschem Text einer; tr() sucht dort nach dem deutschen
 * Wortlaut. Übersetzt wird an wenigen Stellen, durch die fast alle Texte
 * laufen:
 *  - snprintf (hier umgeleitet auf ncn_snprintf): der Formatstring, also
 *    alle zusammengesetzten Meldungen. Die englische Fassung hat dieselben
 *    Platzhalter in derselben Reihenfolge (tools/sprache.py prüft das).
 *  - Meldungen, Dialoge, Listen, Fortschrittsanzeige (ui.c) und
 *    vfs_set_error: Titel, Beschriftungen, feste Texte.
 * Was daran vorbeigeht (ein Text, der direkt auf den Schirm kommt), trägt
 * ein ausdrückliches tr().
 *
 * Ohne NCN_I18N (Tests auf dem Bausystem) bleibt alles deutsch.
 */
#ifndef NCN_LANG_H
#define NCN_LANG_H

#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifdef NCN_I18N
extern int ncn_lang;            /* 0 = Deutsch, 1 = Englisch */
/* Sprache wählen: Umgebung NCN_LANG (de/en), sonst der Wunsch aus NCN.INI
 * (language=de|en), sonst nach dem Land von DOS (COUNTRY=): Deutschland,
 * Österreich, Schweiz deutsch, alle anderen englisch. */
void ncn_lang_init (const char *wish);
/* Deutscher Text -> Text in der gewählten Sprache; derselbe Zeiger, wenn
 * die Sprache Deutsch ist oder es den Text in der Tabelle nicht gibt */
const char *tr (const char *s);
int ncn_snprintf (char *buf, size_t size, const char *fmt, ...) __attribute__ ((format (printf, 3, 4)));
#ifndef __cplusplus
#define snprintf ncn_snprintf
#endif
#else
#define tr(s) (s)
#endif

#ifdef __cplusplus
}
#endif

#endif
