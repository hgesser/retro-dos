/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Dateioperationen: F5 Kopieren, F6 Umbenennen/Verschieben, F7 Ordner,
 * F8 Löschen, File attributes, Find file. Kopiert wird immer binär, mit
 * Datum und Attributen, lokal und auf Freigaben (auch gemischt).
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "ncn.h"

#define COPY_BUF 65536

typedef struct
{
    int overwrite_all, skip_all, abort;
    int nonempty_all;
    long long total, done;
    int move;
} op_ctx;

static unsigned char *copy_buf;

/* Ausgewählte Einträge: markierte oder der unter dem Cursor */
static int
collect (panel *p, fentry ***out)
{
    int i, n = 0;
    fentry **list;

    list = xmalloc ((size_t) (p->n + 1) * sizeof (fentry *));
    if (p->nmarked > 0)
    {
        for (i = 0; i < p->n; i++)
            if (p->e[i].marked && strcmp (p->e[i].name, "..") != 0)
                list[n++] = &p->e[i];
    }
    else if (panel_current (p) != NULL && strcmp (panel_current (p)->name, "..") != 0)
        list[n++] = panel_current (p);
    *out = list;
    return n;
}

/* Gleiches Laufwerk bzw. gleiche Freigabe? Dann lässt sich verschieben, indem
 * nur umbenannt wird. Bei Freigaben zählt die Sache, nicht die Schreibweise:
 * //server/daten und //10.0.0.5/daten können dieselbe Freigabe sein. */
static int
same_location (const char *a, const char *b)
{
    char ra[NCN_PATH], rb[NCN_PATH];
    const char *p;
    int i;

    if (vfs_is_net (a) != vfs_is_net (b) || vfs_is_ftp (a) != vfs_is_ftp (b))
        return 0;
    if (vfs_is_ftp (a))
        return ftp_same_site (a, b);    /* derselbe Server: RNFR/RNTO */
    if (!vfs_is_net (a))
        return toupper ((unsigned char) a[0]) == toupper ((unsigned char) b[0]);
    /* jeweils //server/freigabe herausschneiden */
    for (i = 0; i < 2; i++)
    {
        const char *s = i == 0 ? a : b;
        char *r = i == 0 ? ra : rb;

        p = strchr (s + 2, '/');
        if (p == NULL || p[1] == '\0')
            return 0;
        p = strchr (p + 1, '/');
        snprintf (r, NCN_PATH, "%.*s", p != NULL ? (int) (p - s) : (int) strlen (s), s);
    }
    return vfs_same_file (ra, rb);
}

/* Ist b gleich a oder liegt b in a? (Ordner in sich selbst kopieren verhindern.)
 * Erst nach der Schreibweise, dann nach der Sache: b und jeder Ordner darüber
 * wird mit a verglichen, denn derselbe Ordner kann anders heißen (kurzer statt
 * langer Name, Adresse statt Servername). */
static int
is_inside (const char *a, const char *b)
{
    size_t n = strlen (a);
    char up[NCN_PATH];

    if (str_nicmp (a, b, n) == 0 && (b[n] == '\0' || b[n] == '\\' || b[n] == '/'))
        return 1;
    if (strlen (b) >= sizeof (up))
        return 0;
    strcpy (up, b);
    do
        if (vfs_same_file (a, up))
            return 1;
    while (path_parent (up, NULL));
    return 0;
}

/* Summe für die Fortschrittsanzeige. Größen von einem Server können beliebig
 * sein; die Summe soll dabei nicht überlaufen. */
static void
add_total (op_ctx *c, unsigned long long size)
{
    const long long max = 0x7FFFFFFFFFFFFFFFLL;

    if (size > (unsigned long long) (max - c->total))
        c->total = max;
    else
        c->total += (long long) size;
}

/* Größe aller Dateien unter path zusammenzählen. Je Ordner einmal Anzeige
 * und Esc: Ein großer Baum (oder ein Server, der endlos Ordner liefert) lässt
 * sich so abbrechen; c->abort ist dann gesetzt. */
static void
count_tree (const char *path, const fentry *e, op_ctx *c, int depth)
{
    fentry *list;
    int n, i;

    if (c->abort)
        return;
    if (!(e->attr & A_DIR))
    {
        add_total (c, e->size);
        return;
    }
    if (depth > 32)
        return;
    if (progress_update ("Dateien werden gezählt...", path, 0, 0))
    {
        c->abort = 1;
        return;
    }
    if (vfs_for (path)->list (path, &list, &n) != 0)
        return;
    for (i = 0; i < n && !c->abort; i++)
    {
        char sub[NCN_PATH];

        path_join (sub, path, list[i].name);
        count_tree (sub, &list[i], c, depth + 1);
    }
    free (list);
}

/* 0 = weiter, 1 = Datei überspringen, -1 = alles abbrechen */
static int
ask_error (const char *title, const char *what, const char *path)
{
    char text[900];
    int r;

    snprintf (text, sizeof (text), "%s\n%s\n%s", what, path, vfs_error ());
    r = msg_box (title, text, "&Weiter|&Abbruch", 1);
    return r == 0 ? 1 : -1;
}

/* Ziel existiert: 0 = überschreiben, 1 = überspringen, -1 = Abbruch */
static int
ask_overwrite (op_ctx *c, const char *dst, const fentry *src, const fentry *old)
{
    char text[900], s1[20], s2[20], d1[12], d2[12], t1[8], t2[8];
    int r;

    if (c->overwrite_all || !cfg.confirm_overwrite)
        return 0;
    if (c->skip_all)
        return 1;
    fmt_size (s1, src->size, 15);
    fmt_size (s2, old->size, 15);
    fmt_date (d1, src->mtime);
    fmt_date (d2, old->mtime);
    fmt_time (t1, src->mtime);
    fmt_time (t2, old->mtime);
    snprintf (text, sizeof (text), "Die Datei gibt es schon:\n%s\n\nNeu:        %15s  %s %s\n"
              "Vorhanden:  %15s  %s %s", dst, s1, d1, t1, s2, d2, t2);
    r = msg_box ("Warnung", text, "Über&schreiben|&Alle|Ü&berspringen|&Keine|Abbru&ch", 1);
    switch (r)
    {
    case 0: return 0;
    case 1: c->overwrite_all = 1; return 0;
    case 2: return 1;
    case 3: c->skip_all = 1; return 1;
    default: return -1;
    }
}

static int
progress (op_ctx *c, const char *src, const char *dst)
{
    char l1[NCN_PATH + 8], l2[NCN_PATH + 8];

    snprintf (l1, sizeof (l1), "%s", src);
    snprintf (l2, sizeof (l2), "%s %s", dst != NULL ? tr ("nach") : "", dst != NULL ? dst : "");
    if (progress_update (l1, l2, c->done, c->total))
        c->abort = 1;
    return c->abort;
}

#define COPY_TMP "NCNCOPY.$$$"      /* Zwischenname im Zielordner beim Ersetzen */

/* Unter welchem Namen kommt ein Eintrag im Zielordner an? Auf Freigaben und
 * auf Laufwerken mit langen Namen unverändert, ebenso wenn der Name schon ins
 * 8.3-Schema passt. Sonst würde DOS ihn stillschweigend abschneiden, und
 * "Rechnung 2023-01.pdf" und "Rechnung 2023-02.pdf" landeten beide in
 * RECHNUNG.PDF. Dann bekommt er einen kurzen Namen wie unter Windows
 * (RECHNU~1.PDF), und zwar den ersten, den es im Zielordner noch nicht gibt.
 * Welcher lange Name zu welchem kurzen gehört, merkt sich niemand: Wer
 * dasselbe zweimal kopiert, bekommt beim zweiten Mal ~2-Namen.
 * out hat NCN_NAMELEN Bytes. */
static void
target_name (const char *dir, const char *name, char *out)
{
    int n;

    snprintf (out, NCN_NAMELEN, "%s", name);
    if (vfs_is_net (dir) || dos_valid_83 (name) || vfs_local_lfn (dir))
        return;
    for (n = 1; n < 10000; n++)
    {
        char alias[13], path[NCN_PATH];
        fentry st;

        dos_83_alias (name, n, alias);
        snprintf (out, NCN_NAMELEN, "%s", alias);
        if (path_join (path, dir, alias) != 0 || vfs_for (path)->stat (path, &st) != 0)
            return;
    }
}

/* Zielordner eines Pfads (für den Zwischennamen) */
static int
sibling_path (char *out, const char *path, const char *name)
{
    char dir[NCN_PATH];

    snprintf (dir, sizeof (dir), "%s", path);
    if (!path_parent (dir, NULL))
        return -1;
    return path_join (out, dir, name);
}

/* Eine Datei binär kopieren. 0 = ok, 1 = übersprungen, -1 = Abbruch.
 *
 * Gibt es das Ziel schon, wird in eine Zwischendatei im selben Ordner
 * geschrieben. Erst wenn die Kopie vollständig und fehlerfrei geschlossen ist,
 * verschwindet die alte Datei (und erst dann ihr Schreibschutz), und die neue
 * bekommt ihren Namen. Bei jedem Fehler und bei Esc bleibt die alte unberührt.
 * Vollständig heißt: mindestens so viele Bytes, wie die offene Quelle groß
 * ist. Ein Server, der mittendrin "Dateiende" meldet, ergibt sonst eine
 * verstümmelte Kopie, und beim Verschieben würde danach die Quelle gelöscht. */
static int
copy_file (op_ctx *c, const char *src, const char *dst, const fentry *se)
{
    vfs_ops *in = vfs_for (src), *out = vfs_for (dst);
    fentry old;
    void *hi, *ho;
    long n;
    long long done0 = c->done, copied = 0, expect;
    char tmp[NCN_PATH], err[400];
    const char *wr = dst;           /* wohin geschrieben wird */
    int replace = 0;

    if (vfs_same_file (src, dst))
    {
        vfs_set_error ("Eine Datei kann nicht auf sich selbst kopiert werden");
        return ask_error ("Kopieren", "Fehler:", src);
    }
    if (out->stat (dst, &old) == 0)
    {
        int r;

        if (old.attr & A_DIR)
        {
            vfs_set_error ("Am Ziel gibt es einen Ordner mit diesem Namen");
            return ask_error ("Kopieren", "Fehler:", dst);
        }
        r = ask_overwrite (c, dst, se, &old);
        if (r != 0)
        {
            c->done += (long long) se->size;
            return r;
        }
        if (sibling_path (tmp, dst, COPY_TMP) != 0)
        {
            vfs_set_error ("Pfad zu lang");
            return ask_error ("Kopieren", "Fehler:", dst);
        }
        replace = 1;
        wr = tmp;
    }
    if (progress (c, src, dst))
        return -1;
    hi = in->open (src, 0);
    if (hi == NULL)
        return ask_error ("Kopieren", "Kann nicht lesen:", src);
    expect = in->size (hi);
    if (expect < 0)
        expect = se->size > 0x7FFFFFFFFFFFFFFFULL ? 0 : (long long) se->size;
    if (replace)
        out->unlink (tmp);          /* Rest eines früheren Abbruchs */
    ho = out->open (wr, 1);
    if (ho == NULL)
    {
        in->close (hi);
        return ask_error ("Kopieren", "Kann nicht anlegen:", dst);
    }
    for (;;)
    {
        n = in->read (hi, copy_buf, COPY_BUF);
        if (n < 0 || n > COPY_BUF)
        {
            if (n > COPY_BUF)
                vfs_set_error ("Lesefehler (unmögliche Länge)");
            snprintf (err, sizeof (err), "%s", vfs_error ());
            in->close (hi);
            out->close (ho);
            out->unlink (wr);
            vfs_set_error ("%s", err);
            return ask_error ("Kopieren", "Lesefehler:", src);
        }
        if (n == 0)
            break;
        if (out->write (ho, copy_buf, n) != n)
        {
            snprintf (err, sizeof (err), "%s", vfs_error ());
            in->close (hi);
            out->close (ho);
            out->unlink (wr);
            vfs_set_error ("%s", err);
            return ask_error ("Kopieren", "Schreibfehler:", dst);
        }
        copied += n;
        c->done += n;
        if (progress (c, src, dst))
        {
            in->close (hi);
            out->close (ho);
            out->unlink (wr);
            return -1;
        }
    }
    in->close (hi);
    if (out->close (ho) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        out->unlink (wr);
        vfs_set_error ("%s", err);
        return ask_error ("Kopieren", "Schreibfehler:", dst);
    }
    if (copied < expect)
    {
        out->unlink (wr);
        vfs_set_error ("Nur %lld von %lld Bytes erhalten, die Kopie wäre unvollständig", copied, expect);
        return ask_error ("Kopieren", "Lesefehler:", src);
    }
    if (replace)
    {
        /* Jetzt erst die alte Datei entfernen */
        if (old.attr & A_RDONLY)
            out->setattr (dst, old.attr & ~A_RDONLY);
        if (out->unlink (dst) != 0)
        {
            snprintf (err, sizeof (err), "%s", vfs_error ());
            if (old.attr & A_RDONLY)
                out->setattr (dst, old.attr);
            out->unlink (tmp);
            vfs_set_error ("%s", err);
            return ask_error ("Kopieren", "Kann nicht ersetzen:", dst);
        }
        if (out->rename (tmp, dst) != 0)
        {
            /* Die alte Datei ist weg, die neue hat noch den Zwischennamen:
             * auf keinen Fall löschen, sondern sagen, wo sie liegt */
            snprintf (err, sizeof (err), "%s", vfs_error ());
            vfs_set_error ("%s\nDie neue Datei liegt als %s im Zielordner.", err, COPY_TMP);
            return ask_error ("Kopieren", "Kann nicht umbenennen:", dst);
        }
    }
    c->done = done0 + (long long) (se->size > 0x7FFFFFFFFFFFFFFFULL ? 0 : se->size);
    /* Datum und Attribute übernehmen, in einem Schritt */
    out->setmeta (dst, 0, (se->attr & (A_RDONLY | A_HIDDEN | A_SYSTEM)) != 0,
                  (se->attr & (A_RDONLY | A_HIDDEN | A_SYSTEM)) | A_ARCH, se->mtime);
    return 0;
}

static int delete_tree (op_ctx *c, const char *path, const fentry *e, int ask);

static int
copy_tree (op_ctx *c, const char *src, const char *dst, const fentry *se, int depth)
{
    fentry *list, st;
    int n, i, rc = 0, any_skip = 0;

    if (!(se->attr & A_DIR))
        return copy_file (c, src, dst, se);
    if (is_inside (src, dst))
    {
        vfs_set_error ("Ein Ordner kann nicht in sich selbst kopiert werden");
        return ask_error ("Kopieren", "Fehler:", dst);
    }
    if (depth > 32)
    {
        vfs_set_error ("Zu tief verschachtelt");
        return ask_error ("Kopieren", "Fehler:", src);
    }
    /* einmal je Ordner Anzeige und Esc (auch wenn er keine Dateien enthält) */
    if (progress (c, src, dst))
        return -1;
    if (vfs_for (dst)->stat (dst, &st) == 0)
    {
        if (!(st.attr & A_DIR))
        {
            vfs_set_error ("Am Ziel gibt es eine Datei mit diesem Namen");
            return ask_error ("Kopieren", "Fehler:", dst);
        }
    }
    else if (vfs_for (dst)->mkdir (dst) != 0)
        return ask_error ("Kopieren", "Kann Ordner nicht anlegen:", dst);
    tree_invalidate ();
    if (vfs_for (src)->list (src, &list, &n) != 0)
        return ask_error ("Kopieren", "Kann Ordner nicht lesen:", src);
    for (i = 0; i < n && rc >= 0; i++)
    {
        char s[NCN_PATH], d[NCN_PATH], tn[NCN_NAMELEN];

        path_join (s, src, list[i].name);
        target_name (dst, list[i].name, tn);
        path_join (d, dst, tn);
        rc = copy_tree (c, s, d, &list[i], depth + 1);
        if (rc == 1)
            any_skip = 1;
        if (rc == 0 && c->move)
        {
            /* beim Verschieben die Quelle gleich entfernen */
            if (list[i].attr & A_DIR)
                ;   /* Unterordner wurde schon geleert und gelöscht */
            else
            {
                if (list[i].attr & A_RDONLY)
                    vfs_for (s)->setattr (s, list[i].attr & ~A_RDONLY);
                if (vfs_for (s)->unlink (s) != 0)
                    any_skip = 1;       /* Quelle bleibt, also auch ihr Ordner */
            }
        }
    }
    free (list);
    if (rc >= 0 && c->move && !any_skip)
    {
        vfs_for (src)->rmdir (src);
        tree_invalidate ();
    }
    if (se->attr & (A_RDONLY | A_HIDDEN | A_SYSTEM))
        vfs_for (dst)->setmeta (dst, 1, 1, se->attr & (A_RDONLY | A_HIDDEN | A_SYSTEM), 0);
    return rc < 0 ? -1 : (any_skip ? 1 : 0);
}

/* Verschieben innerhalb eines Laufwerks oder einer Freigabe durch Umbenennen.
 * 0 = erledigt, 1 = übersprungen, -1 = Abbruch, 2 = muss kopiert werden.
 * Ein vorhandenes Ziel wird nie stillschweigend ersetzt (rename() der
 * DJGPP-Bibliothek täte das): erst die Rückfrage. Beim Ersetzen kommt die alte
 * Datei unter einem Zwischennamen beiseite und wird erst gelöscht, wenn die
 * neue ihren Platz hat. */
static int
move_by_rename (op_ctx *c, const char *s, const char *d, const fentry *se)
{
    vfs_ops *v = vfs_for (s);
    fentry old;
    char tmp[NCN_PATH], err[400];
    int r;

    if (strcmp (s, d) == 0)
        return 1;               /* nichts zu tun */
    if (progress (c, s, d))
        return -1;
    /* Dieselbe Datei unter anderem Namen (nur Groß/Klein geändert, kurzer
     * statt langer Name) ist ein gewöhnliches Umbenennen. */
    if (!vfs_same_file (s, d) && v->stat (d, &old) == 0)
    {
        if ((old.attr & A_DIR) || (se->attr & A_DIR))
            return 2;           /* Ordner: zusammenführen bzw. Meldung beim Kopieren */
        r = ask_overwrite (c, d, se, &old);
        if (r != 0)
            return r;
        if (sibling_path (tmp, d, COPY_TMP) != 0)
            return 2;
        v->unlink (tmp);        /* Rest eines früheren Abbruchs */
        if (v->rename (d, tmp) != 0)
            return 2;           /* so nicht ersetzbar: der Weg über das Kopieren meldet es */
        if (v->rename (s, d) != 0)
        {
            snprintf (err, sizeof (err), "%s", vfs_error ());
            v->rename (tmp, d); /* alte Datei zurück an ihren Platz */
            vfs_set_error ("%s", err);
            return ask_error ("Verschieben", "Kann nicht umbenennen:", s);
        }
        if (old.attr & A_RDONLY)
            v->setattr (tmp, old.attr & ~A_RDONLY);
        v->unlink (tmp);
        return 0;
    }
    if (se->attr & A_DIR)
        tree_invalidate ();
    return v->rename (s, d) == 0 ? 0 : 2;
}

void
op_copy_move (int move)
{
    panel *p = &pnl[active], *o = &pnl[1 - active];
    fentry **list;
    int n = collect (p, &list), i, rc = 0;
    char dest[NCN_PATH], prompt[NCN_PATH + 64], ddir[NCN_PATH], dname[NCN_NAMELEN] = "";
    const char *title = move ? tr ("Umbenennen/Bewegen") : tr ("Kopieren");
    unsigned char *todo;
    fentry st;
    op_ctx c;
    int dest_is_dir;

    if (n == 0)
    {
        free (list);
        return;
    }
    if (move && vfs_is_arc (p->path))
    {
        msg_error (title, "Archive sind nur lesbar.\nDateien daraus lassen sich nur kopieren (F5).");
        free (list);
        return;
    }
    vfs_arc_forget ();          /* verschobene Archivdateien nicht offen halten */
    if (move && vfs_is_share_list (p->path))
    {
        msg_error (title, "Freigaben lassen sich von hier aus nicht\nverschieben oder umbenennen.");
        free (list);
        return;
    }
    /* Im Tree-Panel zeigt das andere Panel den Ordner selbst: Dort ist der
     * Name der Vorschlag (umbenennen bzw. daneben kopieren) */
    if (o->on && !(o->mode == PM_INFO || o->mode == PM_QUICK) && p->mode != PM_TREE)
        snprintf (dest, sizeof (dest), "%s", o->path);
    else if (n == 1)
        snprintf (dest, sizeof (dest), "%s", list[0]->name);
    else
        snprintf (dest, sizeof (dest), "%s", p->path);
    if (n == 1)
        snprintf (prompt, sizeof (prompt), "\"%s\" %s nach:", list[0]->name,
                  move ? tr ("umbenennen/verschieben") : tr ("kopieren"));
    else
        snprintf (prompt, sizeof (prompt), "%d Dateien %s nach:", n,
                  move ? tr ("verschieben") : tr ("kopieren"));
    if (!input_box (title, prompt, dest, sizeof (dest), 0) || dest[0] == '\0')
    {
        free (list);
        return;
    }
    /* Ziel deuten */
    if (!vfs_is_net (dest) && !(isalpha ((unsigned char) dest[0]) && dest[1] == ':'))
    {
        char tmp[NCN_PATH];

        if (dest[0] == '\\' && !vfs_is_net (p->path))
            snprintf (tmp, sizeof (tmp), "%.2s%s", p->path, dest);
        else
            path_join (tmp, p->path, dest);
        snprintf (dest, sizeof (dest), "%s", tmp);
    }
    path_normalize (dest);
    if (vfs_is_arc (dest))
    {
        msg_error (title, "In Archive kann NCN nichts packen, sie sind nur lesbar.\n"
                   "Ziel bitte außerhalb des Archivs wählen.");
        free (list);
        return;
    }
    dest_is_dir = vfs_for (dest)->stat (dest, &st) == 0 && (st.attr & A_DIR);
    if (dest_is_dir)
        snprintf (ddir, sizeof (ddir), "%s", dest);
    else if (n == 1)
    {
        snprintf (ddir, sizeof (ddir), "%s", dest);
        path_parent (ddir, dname);
    }
    else
    {
        if (msg_box (title, "Den Zielordner gibt es nicht.\nAnlegen?", "&Ja|&Nein", 0) != 0)
        {
            free (list);
            return;
        }
        tree_invalidate ();
        if (vfs_for (dest)->mkdir (dest) != 0)
        {
            msg_error ("Fehler", "%s\n%s", dest, vfs_error ());
            free (list);
            return;
        }
        snprintf (ddir, sizeof (ddir), "%s", dest);
    }
    if (vfs_is_share_list (ddir))
    {
        msg_error (title, "%s ist die Liste der Freigaben.\nDateien gehören in eine Freigabe:\n"
                   "//server/freigabe/...", ddir);
        free (list);
        return;
    }

    memset (&c, 0, sizeof (c));
    c.move = move;
    if (copy_buf == NULL)
        copy_buf = xmalloc (COPY_BUF);
    todo = xmalloc ((size_t) n);
    memset (todo, 1, (size_t) n);
    progress_open (title);

    /* 1. Verschieben auf demselben Laufwerk bzw. derselben Freigabe ist nur
     *    ein Umbenennen. Das kommt vor dem Zählen: Dafür muss kein einziger
     *    Ordner gelesen werden. */
    for (i = 0; move && i < n && rc >= 0; i++)
    {
        char s[NCN_PATH], d[NCN_PATH], tn[NCN_NAMELEN];
        int r;

        if (path_join (s, p->path, list[i]->name) != 0)
            continue;
        target_name (ddir, dname[0] ? dname : list[i]->name, tn);
        if (path_join (d, ddir, tn) != 0 || !same_location (s, d))
            continue;
        r = move_by_rename (&c, s, d, list[i]);
        if (r == 2)
            continue;           /* geht nur über Kopieren und Löschen */
        todo[i] = 0;
        if (r == 0)
            list[i]->marked = 0;
        else if (r < 0)
            rc = -1;
    }
    /* 2. Zählen, was zu kopieren bleibt (Esc bricht ab) */
    if (rc >= 0)
    {
        progress_update ("Dateien werden gezählt...", "", 0, 0);
        for (i = 0; i < n && !c.abort; i++)
        {
            char s[NCN_PATH];

            if (!todo[i])
                continue;
            path_join (s, p->path, list[i]->name);
            count_tree (s, list[i], &c, 0);
        }
        if (c.abort)
            rc = -1;
    }
    /* 3. Kopieren */
    for (i = 0; i < n && rc >= 0; i++)
    {
        char s[NCN_PATH], d[NCN_PATH], tn[NCN_NAMELEN];

        if (!todo[i])
            continue;
        path_join (s, p->path, list[i]->name);
        target_name (ddir, dname[0] ? dname : list[i]->name, tn);
        path_join (d, ddir, tn);
        rc = copy_tree (&c, s, d, list[i], 0);
        if (rc == 0)
        {
            list[i]->marked = 0;
            if (move && !(list[i]->attr & A_DIR))
            {
                if (list[i]->attr & A_RDONLY)
                    vfs_for (s)->setattr (s, list[i]->attr & ~A_RDONLY);
                if (vfs_for (s)->unlink (s) != 0)
                    rc = ask_error ("Verschieben", "Quelle nicht löschbar:", s);
            }
        }
    }
    progress_close ();
    free (todo);
    free (list);
    panel_read (p, NULL);
    if (o->on)
        panel_read (o, dname[0] ? dname : NULL);
}

/* ------------------------------------------------------------------ F7 */

void
op_mkdir (void)
{
    panel *p = &pnl[active];
    char name[NCN_NAMELEN] = "", path[NCN_PATH];

    if (!input_box ("Verzeichnis erstellen", "Ordner anlegen:", name, sizeof (name), 0) || name[0] == '\0')
        return;
    if (vfs_is_net (name) || (isalpha ((unsigned char) name[0]) && name[1] == ':'))
        snprintf (path, sizeof (path), "%s", name);
    else
        path_join (path, p->path, name);
    path_normalize (path);      /* "..\\neu" auflösen; die Dateisysteme nehmen nur fertige Pfade */
    if (vfs_is_arc (path))
    {
        msg_error ("Verzeichnis erstellen", "Archive sind nur lesbar.");
        return;
    }
    if (vfs_is_net (path))
    {
        char up[NCN_PATH];

        snprintf (up, sizeof (up), "%s", path);
        if (path_is_root (path) || !path_parent (up, NULL) || path_is_root (up))
        {
            msg_error ("Fehler", "Eine Freigabe lässt sich von hier aus nicht anlegen.\n"
                       "Ordner gehören in eine Freigabe: //server/freigabe/ordner");
            return;
        }
    }
    tree_invalidate ();
    if (vfs_for (path)->mkdir (path) != 0)
    {
        msg_error ("Fehler", "Ordner nicht angelegt:\n%s\n%s", path, vfs_error ());
        return;
    }
    panel_read (p, path_base (path));
    if (pnl[1 - active].on && strcmp (pnl[1 - active].path, p->path) == 0)
        panel_read (&pnl[1 - active], NULL);
}

/* ------------------------------------------------------------------ F8 */

static int
delete_file (op_ctx *c, const char *path, const fentry *e)
{
    vfs_ops *v = vfs_for (path);

    if (progress (c, path, NULL))
        return -1;
    if (e->attr & A_RDONLY)
        v->setattr (path, e->attr & ~A_RDONLY);
    if (v->unlink (path) != 0)
        return ask_error ("Löschen", "Nicht gelöscht:", path);
    c->done++;
    return 0;
}

static int
delete_tree (op_ctx *c, const char *path, const fentry *e, int ask)
{
    fentry *list;
    int n, i, rc = 0;
    vfs_ops *v = vfs_for (path);

    if (!(e->attr & A_DIR))
        return delete_file (c, path, e);
    if (v->list (path, &list, &n) != 0)
        return ask_error ("Löschen", "Ordner nicht lesbar:", path);
    if (n > 0 && ask && !c->nonempty_all)
    {
        char text[NCN_PATH + 80];
        int r;

        snprintf (text, sizeof (text), "Der Ordner ist nicht leer:\n%s\n\nMit allem Inhalt löschen?", path);
        r = msg_box ("Löschen", text, "&Löschen|&Alle|Ü&berspringen|Abbru&ch", 1);
        if (r == 1)
            c->nonempty_all = 1;
        else if (r == 2)
        {
            free (list);
            return 1;
        }
        else if (r != 0)
        {
            free (list);
            return -1;
        }
    }
    /* Einmal je Ordner Anzeige und Esc, auch wenn er nur Ordner enthält. Erst
     * nach der Rückfrage: Die Anzeige liest die Tastatur leer. */
    if (progress (c, path, NULL))
    {
        free (list);
        return -1;
    }
    for (i = 0; i < n && rc >= 0; i++)
    {
        char sub[NCN_PATH];

        path_join (sub, path, list[i].name);
        rc = delete_tree (c, sub, &list[i], 0);
    }
    free (list);
    if (rc < 0)
        return -1;
    if (e->attr & A_RDONLY)
        v->setattr (path, e->attr & ~A_RDONLY);
    tree_invalidate ();
    if (v->rmdir (path) != 0)
        return ask_error ("Löschen", "Ordner nicht gelöscht:", path);
    return 0;
}

void
op_delete (void)
{
    panel *p = &pnl[active];
    fentry **list;
    int n = collect (p, &list), i, rc = 0;
    char text[NCN_PATH + 80];
    op_ctx c;
    char keep[NCN_NAMELEN] = "";

    if (n == 0)
    {
        free (list);
        return;
    }
    if (vfs_is_arc (p->path))
    {
        msg_error ("Löschen", "Archive sind nur lesbar. Löschen lässt sich\nnur das ganze Archiv (außerhalb, mit F8).");
        free (list);
        return;
    }
    vfs_arc_forget ();          /* gelöschte Archivdateien nicht offen halten */
    if (vfs_is_share_list (p->path))
    {
        /* Die Einträge hier sind ganze Freigaben */
        msg_error ("Löschen", "Freigaben lassen sich von hier aus nicht löschen.");
        free (list);
        return;
    }
    if (n == 1)
        snprintf (text, sizeof (text), "%s löschen?\n%s", (list[0]->attr & A_DIR) ? tr ("Ordner") : tr ("Datei"),
                  list[0]->name);
    else
        snprintf (text, sizeof (text), "%d Dateien löschen?", n);
    if (cfg.confirm_delete && msg_box ("Löschen", text, "&Löschen|&Abbruch", 1) != 0)
    {
        free (list);
        return;
    }
    /* Cursor danach auf den nächsten nicht gelöschten Eintrag */
    for (i = p->cur + 1; i < p->n; i++)
        if (!p->e[i].marked)
        {
            snprintf (keep, sizeof (keep), "%s", p->e[i].name);
            break;
        }
    memset (&c, 0, sizeof (c));
    c.total = n;
    progress_open ("Löschen");
    for (i = 0; i < n && rc >= 0; i++)
    {
        char path[NCN_PATH];

        path_join (path, p->path, list[i]->name);
        rc = delete_tree (&c, path, list[i], 1);
        if (rc == 0)
            list[i]->marked = 0;
    }
    progress_close ();
    free (list);
    panel_read (p, keep[0] ? keep : NULL);
    if (pnl[1 - active].on)
        panel_read (&pnl[1 - active], NULL);
}

/* Retro-DOS: Archive fehlen noch */
void
op_pack (void)
{
    msg_info ("Archiv", "Archive gibt es unter Retro-DOS noch nicht.");
}

/* ------------------------------------------------------------------ Attribute */

static int
parse_datetime (const char *d, const char *t, time_t *out)
{
    int dd, mm, yy, h = 0, mi = 0, s = 0;
    struct tm tm;

    if (sscanf (d, "%d.%d.%d", &dd, &mm, &yy) != 3)
        return -1;
    if (t[0] != '\0' && sscanf (t, "%d:%d:%d", &h, &mi, &s) < 2)
        return -1;
    if (yy < 80)
        yy += 2000;
    else if (yy < 100)
        yy += 1900;
    if (dd < 1 || dd > 31 || mm < 1 || mm > 12 || yy < 1980 || yy > 2107 || h > 23 || mi > 59 || s > 59)
        return -1;
    memset (&tm, 0, sizeof (tm));
    tm.tm_year = yy - 1900;
    tm.tm_mon = mm - 1;
    tm.tm_mday = dd;
    tm.tm_hour = h;
    tm.tm_min = mi;
    tm.tm_sec = s;
    tm.tm_isdst = -1;
    *out = mktime (&tm);
    return 0;
}

void
op_attrib (void)
{
    panel *p = &pnl[active];
    fentry **list;
    int n = collect (p, &list), i;

    if (n == 0)
    {
        free (list);
        return;
    }
    if (vfs_is_arc (p->path))
    {
        msg_error ("Attribute", "Archive sind nur lesbar.");
        free (list);
        return;
    }
    if (n == 1)
    {
        fentry *e = list[0];
        int ro = (e->attr & A_RDONLY) != 0, ar = (e->attr & A_ARCH) != 0;
        int hi = (e->attr & A_HIDDEN) != 0, sy = (e->attr & A_SYSTEM) != 0;
        char date[16] = "", tim[16] = "", date0[16], tim0[16], title[NCN_NAMELEN + 8];
        struct tm *tm = e->mtime != 0 ? localtime (&e->mtime) : NULL;
        form_field f[] = {
            { F_CHECK, 0, 2, "&Schreibgeschützt", NULL, 0, &ro, 0, 0 },
            { F_CHECK, 1, 2, "&Archiv", NULL, 0, &ar, 0, 0 },
            { F_CHECK, 2, 2, "&Versteckt", NULL, 0, &hi, 0, 0 },
            { F_CHECK, 3, 2, "S&ystem", NULL, 0, &sy, 0, 0 },
            { F_INPUT, 5, 2, "&Datum:", date, sizeof (date), NULL, 0, 11 },
            { F_INPUT, 5, 23, "&Zeit:", tim, sizeof (tim), NULL, 0, 9 },
            { F_BUTTON, 7, 6, "Setze&n", NULL, 0, NULL, 0, 0 },
            { F_BUTTON, 7, 20, "Abbru&ch", NULL, 0, NULL, 0, 0 },
        };

        if (tm != NULL)
        {
            snprintf (date, sizeof (date), "%02d.%02d.%04d", tm->tm_mday, tm->tm_mon + 1, tm->tm_year + 1900);
            snprintf (tim, sizeof (tim), "%02d:%02d:%02d", tm->tm_hour, tm->tm_min, tm->tm_sec);
        }
        strcpy (date0, date);
        strcpy (tim0, tim);
        snprintf (title, sizeof (title), "Attribute: %s", e->name);
        if (form_run (title, 13, 46, f, 8, 0) == 6)
        {
            char path[NCN_PATH];
            unsigned na = (e->attr & A_DIR) | (ro ? A_RDONLY : 0) | (ar ? A_ARCH : 0)
                          | (hi ? A_HIDDEN : 0) | (sy ? A_SYSTEM : 0);

            path_join (path, p->path, e->name);
            if (strcmp (date, date0) != 0 || strcmp (tim, tim0) != 0)
            {
                time_t t;

                if (parse_datetime (date, tim, &t) != 0)
                    msg_error ("Fehler", "Datum/Zeit ungültig.\nBeispiel: 08.11.2026  15:47:00");
                else
                {
                    if (e->attr & A_RDONLY)
                        vfs_for (path)->setattr (path, e->attr & ~(A_RDONLY | A_DIR));
                    if (vfs_for (path)->settime (path, t) != 0)
                        msg_error ("Fehler", "%s\n%s", path, vfs_error ());
                    if (e->attr & A_RDONLY)
                        vfs_for (path)->setattr (path, e->attr & ~A_DIR);
                }
            }
            if (na != e->attr && vfs_for (path)->setattr (path, na & ~A_DIR) != 0)
                msg_error ("Fehler", "Attribute nicht gesetzt:\n%s\n%s", path, vfs_error ());
        }
    }
    else
    {
        int sro = 0, sar = 0, shi = 0, ssy = 0, cro = 0, car = 0, chi = 0, csy = 0;
        char title[64];
        form_field f[] = {
            { F_LABEL, 0, 2, "Setzen", NULL, 0, NULL, 0, 0 },
            { F_LABEL, 0, 22, "Entfernen", NULL, 0, NULL, 0, 0 },
            { F_CHECK, 1, 2, "&Schreibgeschützt", NULL, 0, &sro, 0, 0 },
            { F_CHECK, 1, 22, "Schreib&gesch.", NULL, 0, &cro, 0, 0 },
            { F_CHECK, 2, 2, "&Archiv", NULL, 0, &sar, 0, 0 },
            { F_CHECK, 2, 22, "A&rchiv", NULL, 0, &car, 0, 0 },
            { F_CHECK, 3, 2, "&Versteckt", NULL, 0, &shi, 0, 0 },
            { F_CHECK, 3, 22, "Verstec&kt", NULL, 0, &chi, 0, 0 },
            { F_CHECK, 4, 2, "S&ystem", NULL, 0, &ssy, 0, 0 },
            { F_CHECK, 4, 22, "Syste&m", NULL, 0, &csy, 0, 0 },
            { F_BUTTON, 6, 6, "Se&tzen", NULL, 0, NULL, 0, 0 },
            { F_BUTTON, 6, 20, "Abbru&ch", NULL, 0, NULL, 0, 0 },
        };

        snprintf (title, sizeof (title), "Attribute: %d Dateien", n);
        if (form_run (title, 12, 46, f, 12, 0) == 10)
        {
            unsigned set = (sro ? A_RDONLY : 0) | (sar ? A_ARCH : 0) | (shi ? A_HIDDEN : 0) | (ssy ? A_SYSTEM : 0);
            unsigned clr = (cro ? A_RDONLY : 0) | (car ? A_ARCH : 0) | (chi ? A_HIDDEN : 0) | (csy ? A_SYSTEM : 0);

            for (i = 0; i < n; i++)
            {
                char path[NCN_PATH];
                unsigned na = ((list[i]->attr | set) & ~clr) & ~A_DIR;

                path_join (path, p->path, list[i]->name);
                if (na != (list[i]->attr & ~A_DIR) && vfs_for (path)->setattr (path, na) != 0)
                {
                    if (msg_box ("Fehler", vfs_error (), "&Weiter|&Abbruch", 1) != 0)
                        break;
                }
                else
                    list[i]->marked = 0;
            }
        }
    }
    free (list);
    panel_read (p, NULL);
}

/* ------------------------------------------------------------------ Suchen */

typedef struct
{
    char (*hits)[NCN_PATH];
    int n, cap, abort;
    long dirs;
} find_ctx;

static void
find_in (find_ctx *f, const char *dir, const char *mask, int depth)
{
    fentry *list;
    int n, i;

    if (f->abort || depth > 32)
        return;
    f->dirs++;
    if (progress_update ("Suche in:", dir, 0, 0))
    {
        f->abort = 1;
        return;
    }
    if (vfs_for (dir)->list (dir, &list, &n) != 0)
        return;
    for (i = 0; i < n && !f->abort; i++)
    {
        char sub[NCN_PATH];

        path_join (sub, dir, list[i].name);
        if (wildmatch (mask, list[i].name) && f->n < f->cap)
            snprintf (f->hits[f->n++], NCN_PATH, "%s", sub);
        if (list[i].attr & A_DIR)
            find_in (f, sub, mask, depth + 1);
    }
    free (list);
}

void
op_find (void)
{
    static char mask[64] = "*.*";
    panel *p = &pnl[active];
    find_ctx f;
    const char **items;
    int i, sel;

    if (!input_box ("Datei suchen", "Dateien suchen (ab dem aktuellen Ordner):", mask, sizeof (mask), 0)
        || mask[0] == '\0')
        return;
    memset (&f, 0, sizeof (f));
    f.cap = 500;
    f.hits = xmalloc ((size_t) f.cap * NCN_PATH);
    progress_open ("Datei suchen");
    find_in (&f, p->path, mask, 0);
    progress_close ();
    if (f.n == 0)
    {
        msg_info ("Datei suchen", "Keine Dateien gefunden (%ld Ordner durchsucht).", f.dirs);
        free (f.hits);
        return;
    }
    items = xmalloc ((size_t) f.n * sizeof (char *));
    for (i = 0; i < f.n; i++)
        items[i] = f.hits[i];
    sel = list_box ("Gefunden", items, f.n, 0);
    if (sel >= 0)
    {
        char dir[NCN_PATH], name[NCN_NAMELEN];

        snprintf (dir, sizeof (dir), "%s", f.hits[sel]);
        path_parent (dir, name);
        if (panel_chdir (p, dir) == 0)
        {
            for (i = 0; i < p->n; i++)
                if (str_icmp (p->e[i].name, name) == 0)
                {
                    p->cur = i;
                    break;
                }
        }
    }
    free (items);
    free (f.hits);
}
