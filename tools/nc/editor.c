/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * F4: einfacher Editor im Stil des NC-Editors. Die Datei wird ganz geladen;
 * die Zeilenenden (CR/LF oder LF) bleiben je Zeile erhalten, alle 8-Bit-
 * Zeichen gehen durch. Gespeichert wird über die Dateisystem-Schicht, also
 * auch direkt auf der Freigabe (erst in eine Hilfsdatei, dann umbenennen).
 *
 * Der Editor beendet das Programm nie selbst: reicht der Speicher nicht,
 * gibt es eine Meldung und der Text bleibt, wie er war. Beim Speichern wird
 * nichts gelöscht oder überschrieben, bevor der neue Inhalt vollständig in
 * der Hilfsdatei steht.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

#define MAX_FILE (16L * 1024 * 1024)

typedef struct
{
    char *s;                /* darf bei len 0 NULL sein */
    int len, cap;
    unsigned char cr;       /* Zeile endete mit CR/LF */
} eline;

typedef struct
{
    eline *l;
    int n, cap;
    int cx, cy, top, left;
    int modified, overwrite;
    int def_cr;
    char path[NCN_PATH];
    char search[80];
    int sel_a, sel_b;       /* markierte Zeilen (sel_a < 0: keine) */
} editor;

/* Zwischenablage: ganze Zeilen mit Länge (NUL-Bytes gehören zum Text) */
static char **clip;
static int *clip_len;
static int nclip;

static void
oom (void)
{
    msg_error ("Bearbeiten", "Zu wenig Speicher");
}

/* ------------------------------------------------------------------ Zeilen */

static const char *
text_of (const eline *l)
{
    return l->s != NULL ? l->s : "";
}

/* Platz für need Zeichen und die Endmarke; -1 = kein Speicher (Zeile unverändert) */
static int
line_reserve (eline *l, int need)
{
    if (need + 1 > l->cap)
    {
        int nc = l->cap ? l->cap : 16;
        char *p;

        while (nc < need + 1)
        {
            if (nc > 0x20000000)
                return -1;
            nc *= 2;
        }
        p = realloc (l->s, (size_t) nc);
        if (p == NULL)
            return -1;
        l->s = p;
        l->cap = nc;
    }
    return 0;
}

static int
line_set (eline *l, const char *s, int len)
{
    if (l->cap == 0)
    {
        /* neue Zeile: genau passend (beim Laden sind es sehr viele) */
        l->s = malloc ((size_t) len + 1);
        if (l->s == NULL)
            return -1;
        l->cap = len + 1;
    }
    else if (line_reserve (l, len) != 0)
        return -1;
    memcpy (l->s, s, (size_t) len);
    l->s[len] = '\0';
    l->len = len;
    return 0;
}

/* count leere Zeilen bei at einfügen; -1 = kein Speicher (nichts geändert) */
static int
lines_insert (editor *e, int at, int count)
{
    if (e->n + count > e->cap)
    {
        int nc = e->cap ? e->cap : 256;
        eline *p;

        while (nc < e->n + count)
        {
            if (nc > 0x04000000)
                return -1;
            nc *= 2;
        }
        p = realloc (e->l, (size_t) nc * sizeof (eline));
        if (p == NULL)
            return -1;
        e->l = p;
        e->cap = nc;
    }
    memmove (e->l + at + count, e->l + at, (size_t) (e->n - at) * sizeof (eline));
    memset (e->l + at, 0, (size_t) count * sizeof (eline));
    e->n += count;
    return 0;
}

static void
lines_delete (editor *e, int at, int count)
{
    int i;

    for (i = 0; i < count; i++)
        free (e->l[at + i].s);
    memmove (e->l + at, e->l + at + count, (size_t) (e->n - at - count) * sizeof (eline));
    e->n -= count;
    if (e->n == 0)
    {
        /* eine leere Zeile bleibt immer; Platz ist da (eben wurde gelöscht) */
        memset (&e->l[0], 0, sizeof (eline));
        e->l[0].cr = (unsigned char) e->def_cr;
        e->n = 1;
    }
}

/* ------------------------------------------------------------------ Laden/Speichern */

/* Gibt es die Datei? 1 = ja (st gefüllt), 0 = sicher nicht (der Ordner ist
 * lesbar und enthält den Namen nicht), -1 = nicht feststellbar (vfs_error).
 * Ein Netzfehler darf nicht wie "neue Datei" aussehen. */
static int
file_state (vfs_ops *v, const char *path, fentry *st)
{
    char dir[NCN_PATH], err[200];
    const char *name = path_base (path);
    fentry *list = NULL;
    int n = 0, i, found = 0;

    if (v->stat (path, st) == 0)
        return 1;
    snprintf (err, sizeof (err), "%s", vfs_error ());
    snprintf (dir, sizeof (dir), "%s", path);
    if (!path_parent (dir, NULL) || v->list (dir, &list, &n) != 0)
    {
        vfs_set_error ("%s", err[0] != '\0' ? err : tr ("Datei nicht prüfbar"));
        return -1;
    }
    for (i = 0; i < n; i++)
        if (str_icmp (list[i].name, name) == 0)
            found = 1;
    free (list);
    if (found)
    {
        vfs_set_error ("%s", err[0] != '\0' ? err : tr ("Datei nicht lesbar"));
        return -1;
    }
    return 0;
}

static int
load (editor *e)
{
    vfs_ops *v = vfs_for (e->path);
    fentry st;
    void *h;
    char *data;
    long long size;
    long got = 0, n;
    int i, start, ncr = 0, nlf = 0, state;

    e->def_cr = 1;
    state = file_state (v, e->path, &st);
    if (state < 0)
        return -1;
    if (state == 0)
    {
        /* neue Datei */
        if (lines_insert (e, 0, 1) != 0)
        {
            vfs_set_error ("Zu wenig Speicher");
            return -1;
        }
        e->l[0].cr = 1;
        return 0;
    }
    if (st.attr & A_DIR)
    {
        vfs_set_error ("Das ist ein Ordner");
        return -1;
    }
    h = v->open (e->path, 0);
    if (h == NULL)
        return -1;
    size = v->size (h);
    if (size < 0)
        size = (long long) st.size;
    if (size > MAX_FILE)
    {
        v->close (h);
        vfs_set_error ("Datei zu groß für den Editor (max. 16 MB)");
        return -1;
    }
    data = malloc ((size_t) size + 1);
    if (data == NULL)
    {
        v->close (h);
        vfs_set_error ("Zu wenig Speicher");
        return -1;
    }
    while (got < size && (n = v->read (h, data + got, (long) (size - got))) > 0)
        got += n;
    v->close (h);
    if (got < size)
    {
        free (data);
        vfs_set_error ("Datei nicht vollständig lesbar");
        return -1;
    }
    start = 0;
    for (i = 0; i <= got; i++)
    {
        if (i == got || data[i] == '\n')
        {
            int len = i - start, cr = 0;

            if (i < got && len > 0 && data[i - 1] == '\r')
            {
                len--;
                cr = 1;
            }
            if (i < got)
                cr ? ncr++ : nlf++;
            if (lines_insert (e, e->n, 1) != 0 || line_set (&e->l[e->n - 1], data + start, len) != 0)
            {
                free (data);
                vfs_set_error ("Zu wenig Speicher");
                return -1;      /* edit_file gibt die Zeilen frei */
            }
            e->l[e->n - 1].cr = (unsigned char) cr;
            start = i + 1;
        }
    }
    free (data);
    e->def_cr = (nlf > ncr) ? 0 : 1;
    if (e->n > 0)
        e->l[e->n - 1].cr = (unsigned char) e->def_cr;   /* letzte Zeile: ohne Zeilenende */
    return 0;
}

/* Name für eine Hilfsdatei im Ordner dir, die es noch nicht gibt und die
 * nicht die bearbeitete Datei ist: NCNEDIT.$$$, dann .$$1 bis .$$9.
 * 0 = gefunden, -1 = Pfad zu lang, -2 = alle Namen belegt */
static int
temp_name (vfs_ops *v, const char *dir, const char *self, char *out)
{
    static const char last[] = "$123456789";
    int i;

    for (i = 0; last[i] != '\0'; i++)
    {
        char name[16];
        fentry st;

        snprintf (name, sizeof (name), "NCNEDIT.$$%c", last[i]);
        if (path_join (out, dir, name) != 0)
            return -1;
        if (str_icmp (out, self) != 0 && v->stat (out, &st) != 0)
            return 0;
    }
    return -2;
}

/* Text Zeile für Zeile über einen kleinen Puffer schreiben (keine zweite
 * Kopie der Datei im Speicher); 0 = alles geschrieben */
static int
write_text (editor *e, vfs_ops *v, void *h)
{
    static char buf[8192];
    long fill = 0;
    int i;

    for (i = 0; i < e->n; i++)
    {
        const char *s = text_of (&e->l[i]);
        int left = e->l[i].len, eol = 0;
        char end[2] = { 0, 0 };

        if (i < e->n - 1)
        {
            if (e->l[i].cr)
                end[eol++] = '\r';
            end[eol++] = '\n';
        }
        while (left > 0 || eol > 0)
        {
            long room = (long) sizeof (buf) - fill;

            if (room == 0)
            {
                if (v->write (h, buf, fill) != fill)
                    return -1;
                fill = 0;
                continue;
            }
            if (left > 0)
            {
                long take = left < room ? left : room;

                memcpy (buf + fill, s, (size_t) take);
                fill += take;
                s += take;
                left -= (int) take;
            }
            else
            {
                /* Zeilenende: ein oder zwei Bytes, eins je Durchgang */
                buf[fill++] = end[0];
                end[0] = end[1];
                eol--;
            }
        }
    }
    if (fill > 0 && v->write (h, buf, fill) != fill)
        return -1;
    return 0;
}

static int
save_file (editor *e)
{
    vfs_ops *v = vfs_for (e->path);
    char dir[NCN_PATH], tmp[NCN_PATH], old[NCN_PATH], err[300];
    void *h;
    fentry st;
    unsigned attr = 0;
    int state, rc, direct = 0, cleared_ro = 0;

    if (vfs_is_arc (e->path))
    {
        msg_error ("Bearbeiten", "Nicht gespeichert: Archive sind nur lesbar.\n"
                   "Die Datei zuerst mit F5 aus dem Archiv kopieren.");
        return -1;
    }
    /* immer neu nachsehen: nach einem gescheiterten Versuch oder "Speichern
     * unter" stimmt ein gemerkter Stand nicht mehr */
    state = file_state (v, e->path, &st);
    if (state < 0)
    {
        msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\n%s", e->path, vfs_error ());
        return -1;
    }
    if (state == 1)
    {
        attr = st.attr;
        if (attr & A_DIR)
        {
            msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\nDas ist ein Ordner", e->path);
            return -1;
        }
        if (attr & A_RDONLY)
        {
            if (msg_box ("Bearbeiten", "Die Datei ist schreibgeschützt.\nTrotzdem speichern?", "&Ja|&Nein", 1) != 0)
                return -1;
            v->setattr (e->path, attr & ~(A_RDONLY | A_DIR));
            cleared_ro = 1;
        }
    }

    /* erst in eine Hilfsdatei, dann tauschen: bei einem Netzfehler bleibt
     * die alte Datei erhalten */
    snprintf (dir, sizeof (dir), "%s", e->path);
    path_parent (dir, NULL);
    rc = temp_name (v, dir, e->path, tmp);
    if (rc != 0)
    {
        msg_error ("Bearbeiten", rc == -1 ? "Nicht gespeichert, der Pfad ist zu lang:\n%s"
                                    : "Nicht gespeichert, keine Hilfsdatei frei (NCNEDIT.$$$) in\n%s", dir);
        goto failed;
    }
    h = v->open (tmp, 1);
    if (h == NULL)
    {
        /* z. B. kein Recht, neue Dateien anzulegen. Direkt schreiben nur auf
         * ausdrücklichen Wunsch: geht dabei etwas schief, ist die alte Datei weg */
        snprintf (err, sizeof (err), "%s", vfs_error ());
        if (state == 1
            && msg_box ("Bearbeiten", "Hilfsdatei kann nicht angelegt werden.\nDirekt in die Datei schreiben? Bei einem Fehler\n"
                        "ist der alte Inhalt verloren.", "&Nein|&Ja", 1) != 1)
            goto failed;
        direct = 1;
        snprintf (tmp, sizeof (tmp), "%s", e->path);
        h = v->open (tmp, 1);
        if (h == NULL)
        {
            msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\n%s", e->path, state == 1 ? vfs_error () : err);
            goto failed;
        }
    }
    if (write_text (e, v, h) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        v->close (h);
        if (!direct)
            v->unlink (tmp);
        msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\n%s", e->path, err);
        goto failed;
    }
    if (v->close (h) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        if (!direct)
            v->unlink (tmp);
        msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\n%s", e->path, err);
        goto failed;
    }
    if (!direct && state == 1)
    {
        /* alte Datei zur Seite, neue an ihren Platz, dann die alte löschen;
         * scheitert der zweite Schritt, kommt die alte zurück */
        rc = temp_name (v, dir, e->path, old);
        if (rc != 0 || v->rename (e->path, old) != 0)
        {
            snprintf (err, sizeof (err), "%s", rc != 0 ? tr ("keine Hilfsdatei frei") : vfs_error ());
            v->unlink (tmp);
            msg_error ("Bearbeiten", "Nicht gespeichert, alte Datei nicht ersetzbar:\n%s\n%s", e->path, err);
            goto failed;
        }
        if (v->rename (tmp, e->path) != 0)
        {
            snprintf (err, sizeof (err), "%s", vfs_error ());
            if (v->rename (old, e->path) == 0)
            {
                v->unlink (tmp);
                msg_error ("Bearbeiten", "Nicht gespeichert, Umbenennen fehlgeschlagen:\n%s\nDie alte Datei ist unverändert.", err);
                goto failed;
            }
            msg_error ("Bearbeiten", "Umbenennen fehlgeschlagen:\n%s\nAlte Fassung: %s\nNeue Fassung: %s", err, old, tmp);
            return -1;
        }
        if (v->unlink (old) != 0)
            msg_info ("Bearbeiten", "Gespeichert. Die alte Fassung blieb als\n%s", old);
    }
    else if (!direct && v->rename (tmp, e->path) != 0)
    {
        msg_error ("Bearbeiten", "Umbenennen fehlgeschlagen:\n%s\nGespeichert als %s", vfs_error (), tmp);
        return -1;
    }
    if (attr & (A_RDONLY | A_HIDDEN | A_SYSTEM))
        v->setattr (e->path, (attr & ~A_DIR) | A_ARCH);
    e->modified = 0;
    return 0;

failed:
    /* die Datei ist unverändert: auch ihr Schreibschutz soll es sein */
    if (cleared_ro)
        v->setattr (e->path, attr & ~A_DIR);
    return -1;
}

/* ------------------------------------------------------------------ Anzeige */

static int
vis_col (const eline *l, int x)
{
    int i, c = 0;

    for (i = 0; i < x && i < l->len; i++)
        c = (l->s[i] == '\t') ? (c + 8) & ~7 : c + 1;
    return c;
}

static void
draw (editor *e)
{
    int rows = scr_rows - 2, r, ccol;
    char info[80], head[NCN_PATH + 16];

    ccol = vis_col (&e->l[e->cy], e->cx);
    if (e->cy < e->top)
        e->top = e->cy;
    if (e->cy >= e->top + rows)
        e->top = e->cy - rows + 1;
    if (ccol < e->left)
        e->left = ccol;
    if (ccol >= e->left + scr_cols)
        e->left = ccol - scr_cols + 1;

    scr_fill (0, 0, 1, scr_cols, C_VIEW_BAR, ' ');
    snprintf (info, sizeof (info), "Zeile %d/%d  Sp. %d  %s%s%s", e->cy + 1, e->n, ccol + 1,
              e->overwrite ? tr ("Üb") : tr ("Einf"), e->def_cr ? "  CR/LF" : "  LF", e->modified ? "  *" : "");
    snprintf (head, sizeof (head), "Bearbeiten: %s", e->path);
    scr_putsn (0, 0, C_VIEW_BAR, head, scr_cols - (int) strlen (info) - 1);
    scr_puts (0, scr_cols - (int) strlen (info), C_VIEW_BAR, info);
    for (r = 0; r < rows; r++)
    {
        int ln = e->top + r, i, c = 0;
        int attr = C_EDIT;
        eline *l;

        if (ln < e->n && e->sel_a >= 0 && ln >= (e->sel_a < e->sel_b ? e->sel_a : e->sel_b)
            && ln <= (e->sel_a < e->sel_b ? e->sel_b : e->sel_a))
            attr = C_EDIT_BLOCK;
        scr_fill (1 + r, 0, 1, scr_cols, attr, ' ');
        if (ln >= e->n)
            continue;
        l = &e->l[ln];
        /* nur bis zum rechten Rand: Zeilen können Megabytes lang sein */
        for (i = 0; i < l->len && c - e->left < scr_cols; i++)
        {
            int ch = (unsigned char) l->s[i];

            if (ch == '\t')
            {
                c = (c + 8) & ~7;
                continue;
            }
            if (c >= e->left)
                scr_put (1 + r, c - e->left, attr, ch);
            c++;
        }
    }
    {
        static const char *keys[10] = { "Hilfe", "Speich", "", "", "", "", "Suche", "", "", "Beend." };
        int i, w = scr_cols / 10, row = scr_rows - 1;

        scr_fill (row, 0, 1, scr_cols, C_KEYNUM, ' ');
        for (i = 0; i < 10; i++)
        {
            char num[4];

            snprintf (num, sizeof (num), "%d", i + 1);
            scr_puts (row, i * w, C_KEYNUM, num);
            scr_putsn (row, i * w + (int) strlen (num), C_KEYTXT, tr (keys[i]), w - (int) strlen (num) - (i < 9));
        }
    }
    scr_cursor (1 + e->cy - e->top, ccol - e->left);
}

/* ------------------------------------------------------------------ Bearbeiten */

static void
insert_char (editor *e, int ch)
{
    eline *l = &e->l[e->cy];

    if (e->overwrite && e->cx < l->len)
        l->s[e->cx] = (char) ch;
    else
    {
        if (line_reserve (l, l->len + 1) != 0)
        {
            oom ();
            return;
        }
        memmove (l->s + e->cx + 1, l->s + e->cx, (size_t) (l->len - e->cx));
        l->s[e->cx] = (char) ch;
        l->len++;
        l->s[l->len] = '\0';
    }
    e->cx++;
    e->modified = 1;
}

static void
split_line (editor *e)
{
    eline *l;
    int rest;

    if (lines_insert (e, e->cy + 1, 1) != 0)
    {
        oom ();
        return;
    }
    l = &e->l[e->cy];
    rest = l->len - e->cx;
    if (line_set (&e->l[e->cy + 1], text_of (l) + e->cx, rest) != 0)
    {
        /* die eben eingefügte leere Stelle wieder entfernen */
        memmove (e->l + e->cy + 1, e->l + e->cy + 2, (size_t) (e->n - e->cy - 2) * sizeof (eline));
        e->n--;
        oom ();
        return;
    }
    e->l[e->cy + 1].cr = l->cr;
    l->cr = (unsigned char) e->def_cr;
    l->len = e->cx;
    if (l->s != NULL)
        l->s[l->len] = '\0';
    e->cy++;
    e->cx = 0;
    e->modified = 1;
}

static void
join_next (editor *e)
{
    eline *a = &e->l[e->cy], *b;

    if (e->cy + 1 >= e->n)
        return;
    b = &e->l[e->cy + 1];
    if (line_reserve (a, a->len + b->len) != 0)
    {
        oom ();
        return;
    }
    memcpy (a->s + a->len, text_of (b), (size_t) b->len);
    a->len += b->len;
    a->s[a->len] = '\0';
    a->cr = b->cr;
    lines_delete (e, e->cy + 1, 1);
    e->modified = 1;
}

static void
delete_char (editor *e)
{
    eline *l = &e->l[e->cy];

    if (e->cx < l->len)
    {
        memmove (l->s + e->cx, l->s + e->cx + 1, (size_t) (l->len - e->cx));
        l->len--;
        e->modified = 1;
    }
    else
        join_next (e);
}

static void
backspace (editor *e)
{
    if (e->cx > 0)
    {
        e->cx--;
        delete_char (e);
    }
    else if (e->cy > 0)
    {
        e->cy--;
        e->cx = e->l[e->cy].len;
        join_next (e);
    }
}

static int
is_word (int c)
{
    return isalnum (c) || c == '_' || c >= 128;
}

static void
word_right (editor *e)
{
    eline *l = &e->l[e->cy];

    if (e->cx >= l->len)
    {
        if (e->cy + 1 < e->n)
        {
            e->cy++;
            e->cx = 0;
        }
        return;
    }
    while (e->cx < l->len && is_word ((unsigned char) l->s[e->cx]))
        e->cx++;
    while (e->cx < l->len && !is_word ((unsigned char) l->s[e->cx]))
        e->cx++;
}

static void
word_left (editor *e)
{
    eline *l = &e->l[e->cy];

    if (e->cx == 0)
    {
        if (e->cy > 0)
        {
            e->cy--;
            e->cx = e->l[e->cy].len;
        }
        return;
    }
    e->cx--;
    while (e->cx > 0 && !is_word ((unsigned char) l->s[e->cx]))
        e->cx--;
    while (e->cx > 0 && is_word ((unsigned char) l->s[e->cx - 1]))
        e->cx--;
}

/* ------------------------------------------------------------------ Zwischenablage (Zeilen) */

static void
clip_free (void)
{
    int i;

    for (i = 0; i < nclip; i++)
        free (clip[i]);
    free (clip);
    free (clip_len);
    clip = NULL;
    clip_len = NULL;
    nclip = 0;
}

static void
sel_range (editor *e, int *a, int *b)
{
    if (e->sel_a < 0)
    {
        *a = *b = e->cy;
        return;
    }
    *a = e->sel_a < e->sel_b ? e->sel_a : e->sel_b;
    *b = e->sel_a < e->sel_b ? e->sel_b : e->sel_a;
}

/* 0 = kopiert, -1 = kein Speicher (Zwischenablage dann leer) */
static int
copy_lines (editor *e)
{
    int a, b, i;

    sel_range (e, &a, &b);
    clip_free ();
    clip = malloc ((size_t) (b - a + 1) * sizeof (char *));
    clip_len = malloc ((size_t) (b - a + 1) * sizeof (int));
    if (clip == NULL || clip_len == NULL)
    {
        clip_free ();
        oom ();
        return -1;
    }
    for (i = a; i <= b; i++)
    {
        clip[nclip] = malloc ((size_t) e->l[i].len + 1);
        if (clip[nclip] == NULL)
        {
            clip_free ();
            oom ();
            return -1;
        }
        memcpy (clip[nclip], text_of (&e->l[i]), (size_t) e->l[i].len);
        clip[nclip][e->l[i].len] = '\0';
        clip_len[nclip] = e->l[i].len;
        nclip++;
    }
    return 0;
}

static void
cut_lines (editor *e)
{
    int a, b;

    /* ohne Kopie nicht löschen */
    if (copy_lines (e) != 0)
        return;
    sel_range (e, &a, &b);
    lines_delete (e, a, b - a + 1);
    e->cy = a < e->n ? a : e->n - 1;
    e->cx = 0;
    e->sel_a = -1;
    e->modified = 1;
}

static void
paste_lines (editor *e)
{
    int i;

    if (nclip == 0)
        return;
    if (lines_insert (e, e->cy, nclip) != 0)
    {
        oom ();
        return;
    }
    for (i = 0; i < nclip; i++)
    {
        if (line_set (&e->l[e->cy + i], clip[i], clip_len[i]) != 0)
        {
            /* die noch leeren Stellen wieder entfernen; was eingefügt ist, bleibt */
            int rest = nclip - i;

            memmove (e->l + e->cy + i, e->l + e->cy + i + rest,
                     (size_t) (e->n - e->cy - i - rest) * sizeof (eline));
            e->n -= rest;
            oom ();
            break;
        }
        e->l[e->cy + i].cr = (unsigned char) e->def_cr;
    }
    e->cx = 0;
    if (i > 0)
        e->modified = 1;
}

/* ------------------------------------------------------------------ Suchen */

static void
search (editor *e, int again)
{
    int ln, from, len;

    if (!again || e->search[0] == '\0')
        if (!input_box ("Suchen", "Text suchen:", e->search, sizeof (e->search), 0) || e->search[0] == '\0')
            return;
    len = (int) strlen (e->search);
    from = e->cx + (again ? 1 : 0);
    for (ln = e->cy; ln < e->n; ln++, from = 0)
    {
        eline *l = &e->l[ln];
        int i;

        for (i = from; i + len <= l->len; i++)
        {
            int k;

            for (k = 0; k < len; k++)
                if (toupper ((unsigned char) l->s[i + k]) != toupper ((unsigned char) e->search[k]))
                    break;
            if (k == len)
            {
                e->cy = ln;
                e->cx = i;
                return;
            }
        }
    }
    msg_info ("Suchen", "\"%s\" nicht gefunden.", e->search);
}

/* Shift-F2: unter anderem Namen speichern. Eine vorhandene Datei wird nur
 * nach Rückfrage ersetzt. */
static void
save_as (editor *e)
{
    char np[NCN_PATH], keep[NCN_PATH];
    fentry st;
    int state;

    snprintf (np, sizeof (np), "%s", e->path);
    if (!input_box ("Speichern unter", "Speichern unter:", np, sizeof (np), 0) || np[0] == '\0')
        return;
    if (!path_is_abs (np))
    {
        /* nur ein Name: neben die bearbeitete Datei */
        snprintf (keep, sizeof (keep), "%s", e->path);
        path_parent (keep, NULL);
        if (path_join (keep, keep, np) != 0)
        {
            msg_error ("Bearbeiten", "Nicht gespeichert, der Pfad ist zu lang:\n%s", np);
            return;
        }
        snprintf (np, sizeof (np), "%s", keep);
    }
    if (str_icmp (np, e->path) != 0)
    {
        state = file_state (vfs_for (np), np, &st);
        if (state < 0)
        {
            msg_error ("Bearbeiten", "Nicht gespeichert:\n%s\n%s", np, vfs_error ());
            return;
        }
        if (state == 1)
        {
            char q[NCN_NAMELEN + 40];

            snprintf (q, sizeof (q), "%s gibt es schon. Ersetzen?", path_base (np));
            if (msg_box ("Bearbeiten", q, "&Ersetzen|&Abbruch", 1) != 0)
                return;
        }
    }
    /* der neue Name gilt erst, wenn das Speichern geklappt hat */
    snprintf (keep, sizeof (keep), "%s", e->path);
    snprintf (e->path, sizeof (e->path), "%s", np);
    if (save_file (e) != 0)
        snprintf (e->path, sizeof (e->path), "%s", keep);
}

/* ------------------------------------------------------------------ Hauptschleife */

void
edit_file (const char *path)
{
    editor *e = calloc (1, sizeof (editor));
    unsigned short *scrsave;
    int quit = 0, rows, i;

    if (e == NULL)
    {
        oom ();
        return;
    }
    snprintf (e->path, sizeof (e->path), "%s", path);
    e->sel_a = -1;
    if (load (e) != 0)
    {
        msg_error ("Bearbeiten", "%s\n%s", path, vfs_error ());
        for (i = 0; i < e->n; i++)
            free (e->l[i].s);
        free (e->l);
        free (e);
        return;
    }
    scr_save (&scrsave);
    while (!quit)
    {
        int key, shifted;

        rows = scr_rows - 2;
        draw (e);
        scr_flush ();
        key = kbd_get ();
        shifted = (key & K_SHIFTED) != 0;
        key &= ~K_SHIFTED;
        if (shifted && (key == K_UP || key == K_DOWN || key == K_PGUP || key == K_PGDN))
        {
            if (e->sel_a < 0)
                e->sel_a = e->cy;
        }
        else if (key != K_CINS && key != K_DEL && key != K_INS)
            e->sel_a = -1;

        switch (key)
        {
        case K_ESC:
        case K_F (10):
            if (e->modified)
            {
                int r = msg_box ("Bearbeiten", "Die Datei wurde geändert.\nSpeichern?",
                                 "&Speichern|&Verwerfen|&Weiter", 0);

                if (r == 0)
                {
                    if (save_file (e) == 0)
                        quit = 1;
                }
                else if (r == 1)
                    quit = 1;
            }
            else
                quit = 1;
            break;
        case K_F (2):
            save_file (e);
            break;
        case K_SF (2):
            save_as (e);
            break;
        case K_F (7): search (e, 0); break;
        case K_SF (7): search (e, 1); break;
        case K_F (1):
            msg_info ("Bearbeiten", "F2 Speichern, Shift-F2 Speichern unter, F7 Suchen, Shift-F7 weiter\n"
                      "Ins Einfügen/Überschreiben, Strg-Y Zeile löschen\n"
                      "Shift+Pfeile Zeilen markieren, Strg-Ins kopieren,\n"
                      "Shift-Entf ausschneiden, Shift-Ins einfügen\n"
                      "Strg-Pos1/Ende Dateianfang/-ende, Esc/F10 Ende");
            break;
        case K_UP: if (e->cy > 0) e->cy--; break;
        case K_DOWN: if (e->cy + 1 < e->n) e->cy++; break;
        case K_PGUP: e->cy = e->cy > rows - 1 ? e->cy - (rows - 1) : 0; e->top -= rows - 1; if (e->top < 0) e->top = 0; break;
        case K_PGDN: e->cy = e->cy + rows - 1 < e->n ? e->cy + rows - 1 : e->n - 1; e->top += rows - 1; break;
        case K_LEFT:
            if (e->cx > 0)
                e->cx--;
            else if (e->cy > 0)
            {
                e->cy--;
                e->cx = e->l[e->cy].len;
            }
            break;
        case K_RIGHT:
            if (e->cx < e->l[e->cy].len)
                e->cx++;
            else if (e->cy + 1 < e->n)
            {
                e->cy++;
                e->cx = 0;
            }
            break;
        case K_HOME: e->cx = 0; break;
        case K_END: e->cx = e->l[e->cy].len; break;
        case K_CHOME: case K_CPGUP: e->cy = 0; e->cx = 0; break;
        case K_CEND: case K_CPGDN: e->cy = e->n - 1; e->cx = e->l[e->cy].len; break;
        case K_CLEFT: word_left (e); break;
        case K_CRIGHT: word_right (e); break;
        case K_INS:
            if (shifted)
                paste_lines (e);
            else
                e->overwrite = !e->overwrite;
            break;
        case K_CINS: copy_lines (e); e->sel_a = -1; break;
        case K_DEL:
            if (shifted)
                cut_lines (e);
            else
            {
                e->sel_a = -1;
                delete_char (e);
            }
            break;
        case K_BS: backspace (e); break;
        case K_ENTER: split_line (e); break;
        case K_CTRL ('y'):
            lines_delete (e, e->cy, 1);
            if (e->cy >= e->n)
                e->cy = e->n - 1;
            e->cx = 0;
            e->modified = 1;
            break;
        case K_TAB: insert_char (e, '\t'); break;
        default:
            if (key >= 32 && key < 256)
                insert_char (e, key);
            break;
        }
        if (shifted && e->sel_a >= 0)
            e->sel_b = e->cy;
        if (e->cx > e->l[e->cy].len)
            e->cx = e->l[e->cy].len;
    }
    scr_restore (scrsave);
    scr_cursor (-1, 0);
    for (i = 0; i < e->n; i++)
        free (e->l[i].s);
    free (e->l);
    free (e);
}
