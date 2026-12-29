/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Datei blockweise lesen (lokal oder Freigabe), für Betrachter und Programmansicht */
#ifndef NCN_VFILE_H
#define NCN_VFILE_H

#include "ncn.h"

#define BLK 32768
#define NBLK 8

typedef struct
{
    vfs_ops *v;
    void *h;
    long long size;
    unsigned char *data[NBLK];
    long long off[NBLK];
    int len[NBLK];
    unsigned char bad[NBLK];    /* Block unvollständig gelesen: wird neu versucht */
    unsigned stamp[NBLK], clock;
    int last;                   /* zuletzt benutzter Block (schneller Weg in vf_get) */
    int error;                  /* Lesefehler seit dem letzten vf_take_error */
} vfile;

int vf_open (vfile *f, const char *path);  /* -1: nicht lesbar oder Größe unbekannt (vfs_error) */
void vf_close (vfile *f);
int vf_get (vfile *f, long long off);     /* Byte oder -1 hinter dem Ende / nicht lesbar */
/* Zeiger auf die Bytes ab off im Zwischenspeicher, *avail = wie viele dort
 * am Stück liegen (höchstens bis zum Blockende). NULL: hinter dem Ende oder
 * nicht lesbar. Gilt bis zum nächsten vf_get/vf_ptr. Für Suchen. */
const unsigned char *vf_ptr (vfile *f, long long off, int *avail);
/* 1 = seit der letzten Abfrage war etwas nicht lesbar. Die betroffenen
 * Blöcke werden verworfen, der nächste Zugriff liest sie neu. Einmal je
 * Tastendruck abfragen und "Lesefehler" anzeigen. */
int vf_take_error (vfile *f);

#endif
