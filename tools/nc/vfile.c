/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Datei blockweise mit kleinem Zwischenspeicher lesen. Über die
 * Dateisystem-Schicht, also lokal und auf Freigaben.
 *
 * Betrachter und Programmansicht holen fast alles Byte für Byte; deshalb
 * prüft vf_get zuerst den zuletzt benutzten Block. Ein Block, der nicht
 * ganz gelesen werden konnte (Netz weg, Datei gekürzt), gilt nicht als
 * Dateiinhalt: der Fehler wird gemerkt (vf_take_error) und der Block beim
 * nächsten Tastendruck neu gelesen.
 */
#include <stdlib.h>
#include <string.h>

#include "vfile.h"

int
vf_open (vfile *f, const char *path)
{
    int i;

    memset (f, 0, sizeof (*f));
    for (i = 0; i < NBLK; i++)
        f->off[i] = -1;
    f->v = vfs_for (path);
    f->h = f->v->open (path, 0);
    if (f->h == NULL)
        return -1;
    f->size = f->v->size (f->h);
    if (f->size < 0)
    {
        /* keine leere Datei vortäuschen */
        f->v->close (f->h);
        f->h = NULL;
        f->size = 0;
        vfs_set_error ("Dateigröße nicht feststellbar");
        return -1;
    }
    return 0;
}

void
vf_close (vfile *f)
{
    int i;

    if (f->h != NULL)
        f->v->close (f->h);
    f->h = NULL;
    f->size = 0;
    f->last = 0;
    for (i = 0; i < NBLK; i++)
    {
        free (f->data[i]);
        f->data[i] = NULL;
        f->off[i] = -1;
        f->len[i] = 0;
        f->bad[i] = 0;
    }
}

/* Block ab base holen (aus dem Speicher oder von der Datei); Index oder -1 */
static int
load (vfile *f, long long base)
{
    int i, victim = 0;
    long want, got = 0, n;

    for (i = 0; i < NBLK; i++)
        if (f->off[i] == base)
        {
            f->stamp[i] = ++f->clock;
            f->last = i;
            return i;
        }
    /* der zuletzt benutzte Block hat immer den jüngsten Stempel und bleibt */
    for (i = 1; i < NBLK; i++)
        if (f->stamp[i] < f->stamp[victim])
            victim = i;
    if (f->data[victim] == NULL)
    {
        f->data[victim] = malloc (BLK);
        if (f->data[victim] == NULL)
        {
            f->error = 1;
            return -1;
        }
    }
    f->off[victim] = base;
    f->len[victim] = 0;
    f->bad[victim] = 0;
    f->stamp[victim] = ++f->clock;
    f->last = victim;
    want = f->size - base < BLK ? (long) (f->size - base) : BLK;
    if (f->h != NULL && f->v->seek (f->h, base) >= 0)
        while (got < want && (n = f->v->read (f->h, f->data[victim] + got, want - got)) > 0)
            got += n;
    f->len[victim] = (int) got;
    if (got < want)
    {
        f->bad[victim] = 1;
        f->error = 1;
    }
    return victim;
}

/* Byte an Position off, -1 hinter dem Ende */
int
vf_get (vfile *f, long long off)
{
    int i = f->last;

    /* schneller Weg: derselbe Block wie beim letzten Zugriff */
    if (f->len[i] > 0 && off >= f->off[i] && off - f->off[i] < f->len[i])
        return f->data[i][off - f->off[i]];
    if (off < 0 || off >= f->size)
        return -1;
    i = load (f, off - off % BLK);
    if (i < 0 || off - f->off[i] >= f->len[i])
        return -1;
    return f->data[i][off - f->off[i]];
}

const unsigned char *
vf_ptr (vfile *f, long long off, int *avail)
{
    int i;

    *avail = 0;
    if (vf_get (f, off) < 0)
        return NULL;
    i = f->last;        /* vf_get lässt den Block von off als letzten zurück */
    *avail = f->len[i] - (int) (off - f->off[i]);
    return f->data[i] + (off - f->off[i]);
}

int
vf_take_error (vfile *f)
{
    int i, e = f->error;

    f->error = 0;
    if (e)
        for (i = 0; i < NBLK; i++)
            if (f->bad[i])
            {
                f->off[i] = -1;
                f->len[i] = 0;
                f->bad[i] = 0;
            }
    return e;
}
