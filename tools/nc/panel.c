/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Dateipanels im Stil des Norton Commanders: Brief (3 Spalten), Full (Name,
 * Größe, Datum, Zeit), Wide (2 Spalten lange Namen), Info und Quick view.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

panel pnl[2];
int active;
int panels_visible = 1;

static int panel_top, panel_h;     /* Bildschirmzeile, Höhe (ohne Befehlszeile/Tastenleiste) */

void
panel_layout (void)
{
    int half = scr_cols / 2;

    panel_top = cfg.menubar ? 1 : 0;        /* oben die Menüleiste */
    panel_h = scr_rows - 2 - panel_top;
    pnl[0].left = 0;
    pnl[0].width = half;
    pnl[1].left = half;
    pnl[1].width = scr_cols - half;
}

static int
list_rows (void)
{
    return panel_h - 5;     /* Rahmen oben/unten, Kopfzeile, Trennlinie, Statuszeile */
}

static int
columns (const panel *p)
{
    switch (p->mode)
    {
    case PM_BRIEF: return 3;
    case PM_WIDE: return 2;
    case PM_FULL: return 1;
    default: return 0;      /* Info, Quick view, Tree: keine Dateiliste */
    }
}

static int
per_page (const panel *p)
{
    int c = columns (p);

    return (c > 0 ? c : 1) * list_rows ();
}

/* Kann der Benutzer in diesem Panel etwas sehen und auswählen? Nur dann dürfen
 * Enter, F3..F8 usw. auf die Datei unter dem Cursor wirken: Bei ausgeblendeten
 * Panels (Strg-O) oder einem Info-Panel sähe er nicht, was er trifft. */
int
panel_usable (panel *p)
{
    return panels_visible && p->on && columns (p) > 0;
}

/* Quick view und Info werden bei jedem Tastendruck neu gezeichnet. Datei
 * öffnen bzw. freien Platz abfragen (im Netz je ein paar Pakete) deshalb nur,
 * wenn sich etwas geändert hat: andere Datei unter dem Cursor, anderer Ordner
 * oder panel_invalidate_cache() nach einer Dateioperation. */
static struct
{
    int valid;
    char path[NCN_PATH];
    unsigned long long size;
    time_t mtime;
    long n;
    unsigned char buf[4096];
} quick_cache;

static struct
{
    int valid, ok;
    char path[NCN_PATH];
    unsigned long long fr, total;
} info_cache;

void
panel_invalidate_cache (void)
{
    quick_cache.valid = 0;
    info_cache.valid = 0;
}

fentry *
panel_current (panel *p)
{
    if (p->n == 0 || p->cur < 0 || p->cur >= p->n)
        return NULL;
    return &p->e[p->cur];
}

/* ------------------------------------------------------------------ Sortieren */

static int sort_mode;

static const char *
ext_of (const char *name)
{
    const char *d = strrchr (name, '.');

    return (d != NULL && d != name) ? d + 1 : "";
}

static int
cmp_name (const fentry *a, const fentry *b)
{
    return str_icmp (a->name, b->name);
}

static int
cmp_entries (const void *va, const void *vb)
{
    const fentry *a = va, *b = vb;
    int ad = (a->attr & A_DIR) != 0, bd = (b->attr & A_DIR) != 0, r = 0;

    if (strcmp (a->name, "..") == 0)
        return -1;
    if (strcmp (b->name, "..") == 0)
        return 1;
    if (ad != bd)
        return bd - ad;           /* Ordner zuerst */
    if (ad)
        return cmp_name (a, b);   /* Ordner immer nach Namen */
    switch (sort_mode)
    {
    case PS_EXT:
        r = str_icmp (ext_of (a->name), ext_of (b->name));
        break;
    case PS_TIME:
        r = (a->mtime < b->mtime) - (a->mtime > b->mtime);   /* neueste zuerst */
        break;
    case PS_SIZE:
        r = (a->size < b->size) - (a->size > b->size);       /* größte zuerst */
        break;
    }
    return r != 0 ? r : cmp_name (a, b);
}

void
panel_sort (panel *p)
{
    char keep[NCN_NAMELEN] = "";
    int i;

    if (p->n == 0)
        return;
    if (panel_current (p) != NULL)
        snprintf (keep, sizeof (keep), "%s", panel_current (p)->name);
    if (p->sort != PS_UNSORTED)
    {
        sort_mode = p->sort;
        qsort (p->e, (size_t) p->n, sizeof (fentry), cmp_entries);
    }
    for (i = 0; i < p->n; i++)
        if (strcmp (p->e[i].name, keep) == 0)
        {
            p->cur = i;
            break;
        }
}

/* ------------------------------------------------------------------ Einlesen */

static void
recount (panel *p)
{
    int i;

    p->nmarked = 0;
    p->msize = 0;
    for (i = 0; i < p->n; i++)
        if (p->e[i].marked)
        {
            p->nmarked++;
            if (!(p->e[i].attr & A_DIR))
                p->msize += p->e[i].size;
        }
}

static void
sort_entries (fentry *e, int n, int sort)
{
    if (sort != PS_UNSORTED && n > 1)
    {
        sort_mode = sort;
        qsort (e, (size_t) n, sizeof (fentry), cmp_entries);
    }
}

/* Ordner path lesen: gefiltert, ".." vorn, noch unsortiert. Die Liste kommt in
 * eigenen Speicher und das Panel bleibt unberührt: Bei einem Fehler (Netz weg,
 * Anmeldung abgebrochen, kein Speicher) soll die alte Anzeige stehen bleiben
 * und das Programm nicht enden. 0 = gelesen, sonst steht der Grund in vfs_error. */
static int
load_dir (const char *path, const char *filter, fentry **out, int *count)
{
    fentry *e = NULL, *ne;
    int n = 0, i, j = 0, total;

    if (vfs_for (path)->list (path, &e, &n) != 0)
        return -1;
    /* Platz für ".." in derselben Liste: Eine zweite Kopie würde große Ordner
     * (276 Bytes je Eintrag) doppelt im Speicher halten */
    ne = realloc (e, (size_t) (n + 1) * sizeof (fentry));
    if (ne == NULL)
    {
        free (e);
        vfs_set_error ("Zu wenig Speicher für %d Einträge", n);
        return -1;
    }
    e = ne;
    if (!path_is_root (path))
    {
        memmove (&e[1], &e[0], (size_t) n * sizeof (fentry));
        memset (&e[0], 0, sizeof (fentry));
        strcpy (e[0].name, "..");
        e[0].attr = A_DIR;
        j = 1;
    }
    total = n + j;
    for (i = j; i < total; i++)
    {
        if (!cfg.show_hidden && (e[i].attr & (A_HIDDEN | A_SYSTEM)))
            continue;
        if (!(e[i].attr & A_DIR) && filter[0] != '\0' && !wildmatch_list (filter, e[i].name))
            continue;
        if (j != i)
            e[j] = e[i];
        e[j].marked = 0;
        j++;
    }
    *out = e;
    *count = j;
    return 0;
}

static int
cmp_names (const void *a, const void *b)
{
    return strcmp (*(const char *const *) a, *(const char *const *) b);
}

/* Markierungen der alten Liste nach Namen auf die neue übertragen. Sortiert
 * und binär gesucht: Jeden Namen mit jedem zu vergleichen dauert bei einigen
 * tausend markierten Dateien auf einem 386 viele Sekunden, und das nach jedem
 * F3. 0 = erledigt, -1 = kein Speicher. */
static int
carry_marks (const panel *p, fentry *ne, int nn)
{
    const char **names;
    int i, n = 0;

    for (i = 0; i < p->n; i++)
        if (p->e[i].marked)
            n++;
    if (n == 0)
        return 0;
    names = malloc ((size_t) n * sizeof (char *));
    if (names == NULL)
        return -1;
    n = 0;
    for (i = 0; i < p->n; i++)
        if (p->e[i].marked)
            names[n++] = p->e[i].name;
    qsort (names, (size_t) n, sizeof (char *), cmp_names);
    for (i = 0; i < nn; i++)
    {
        const char *key = ne[i].name;

        if (bsearch (&key, names, (size_t) n, sizeof (char *), cmp_names) != NULL)
            ne[i].marked = 1;
    }
    free (names);
    return 0;
}

int
panel_read (panel *p, const char *keep_name)
{
    fentry *ne;
    int nn, i, oldcur = p->cur;
    char keep[NCN_NAMELEN] = "";

    if (p->mode == PM_TREE)
        return 0;               /* der Baum hat keine Dateiliste (tree.c) */
    if (keep_name != NULL)
        snprintf (keep, sizeof (keep), "%s", keep_name);
    else if (panel_current (p) != NULL)
        snprintf (keep, sizeof (keep), "%s", panel_current (p)->name);

    /* Die alte Liste bleibt bei jedem Fehler stehen; die Zähler werden auch
     * dann neu gebildet, weil Dateioperationen Markierungen einzeln löschen. */
    if (load_dir (p->path, p->filter, &ne, &nn) != 0)
    {
        recount (p);
        return -1;
    }
    if (carry_marks (p, ne, nn) != 0)
    {
        free (ne);
        vfs_set_error ("Zu wenig Speicher");
        recount (p);
        return -1;
    }
    free (p->e);
    p->e = ne;
    p->n = nn;
    recount (p);
    sort_entries (p->e, p->n, p->sort);
    panel_invalidate_cache ();
    p->cur = -1;
    if (keep[0] != '\0')
        for (i = 0; i < p->n; i++)
            if (str_icmp (p->e[i].name, keep) == 0)
            {
                p->cur = i;
                break;
            }
    if (p->cur < 0)
        p->cur = oldcur < p->n ? (oldcur < 0 ? 0 : oldcur) : p->n - 1;
    if (p->cur < 0)
        p->cur = 0;
    if (p->top > p->cur)
        p->top = p->cur;
    return 0;
}

void
panel_init (panel *p, const char *path)
{
    memset (p, 0, sizeof (*p));
    snprintf (p->path, sizeof (p->path), "%s", path);
    path_normalize (p->path);
    p->on = 1;
    p->mode = PM_BRIEF;
    p->sort = PS_NAME;
    strcpy (p->filter, "*.*");
}

int
panel_chdir (panel *p, const char *path)
{
    char keep[NCN_NAMELEN] = "", np[NCN_PATH];
    fentry *ne;
    int nn, i, going_up;

    snprintf (np, sizeof (np), "%s", path);
    ftp_take_credentials (np);
    smb_take_credentials (np);
    path_normalize (np);
    /* Beim Wechsel nach oben den Cursor auf den alten Ordner setzen */
    going_up = strlen (np) < strlen (p->path) && strncmp (np, p->path, strlen (np)) == 0;
    if (going_up)
    {
        const char *rest = p->path + strlen (np);

        while (*rest == '\\' || *rest == '/')
            rest++;
        snprintf (keep, sizeof (keep), "%.*s", (int) strcspn (rest, "\\/"), rest);
        if (strlen (keep) > 2 && strcmp (keep + strlen (keep) - 2, "::") == 0)
            keep[strlen (keep) - 2] = '\0';    /* aus einem Archiv: Cursor auf die Archivdatei */
    }
    /* Erst lesen, dann wechseln: Schlägt es fehl (Tippfehler, Anmeldung
     * abgebrochen), bleiben Ordner, Cursor und Markierungen, wie sie waren. */
    if (load_dir (np, p->filter, &ne, &nn) != 0)
    {
        char err[400];

        snprintf (err, sizeof (err), "%s", vfs_error ());
        smb_hide_password (np, sizeof (np));    /* falls die Anmeldung nicht erkannt wurde */
        msg_error ("Fehler", "%s\n%s", np, err);
        return -1;
    }
    snprintf (p->path, sizeof (p->path), "%s", np);
    free (p->e);
    p->e = ne;
    p->n = nn;
    recount (p);
    sort_entries (p->e, p->n, p->sort);
    panel_invalidate_cache ();
    p->top = 0;
    p->cur = 0;
    if (keep[0] != '\0')
        for (i = 0; i < p->n; i++)
            if (str_icmp (p->e[i].name, keep) == 0)
            {
                p->cur = i;
                break;
            }
    if (vfs_is_ftp (p->path))
    {
        /* FTP-Server als "zuletzt benutzt" merken (ftp://benutzer@server) */
        char site[NCN_PATH];
        const char *a = p->path + vfs_ftp_scheme (p->path);

        snprintf (site, sizeof (site), "%.*s", (int) (a - p->path + (int) strcspn (a, "/")), p->path);
        if (strlen (site) < sizeof (cfg.recent[0]))
            config_add_recent (site);
    }
    else if (vfs_is_net (p->path) && !path_is_root (p->path))
    {
        /* Freigabe als "zuletzt benutzt" merken (//server/freigabe) */
        char share[NCN_PATH];
        const char *s = p->path + 2;
        const char *a = strchr (s, '/');
        const char *b = a != NULL ? strchr (a + 1, '/') : NULL;

        snprintf (share, sizeof (share), "%.*s", b != NULL ? (int) (b - p->path) : (int) strlen (p->path),
                  p->path);
        config_add_recent (share);
    }
    return 0;
}

/* Archivdatei e als Ordner betreten: ihr Pfad mit "::" dahinter (vfs_arc.c) */
int
panel_enter_archive (panel *p, const fentry *e)
{
    char np[NCN_PATH];

    if (path_join (np, p->path, e->name) != 0 || strlen (np) + 3 > sizeof (np))
    {
        msg_error ("Fehler", "Der Pfad wird zu lang:\n%s", e->name);
        return -1;
    }
    strcat (np, "::");
    return panel_chdir (p, np);
}

/* Wie panel_chdir, aber für Adressen, die jemand eingibt oder auswählt:
 * "ftp://server" ohne Pfad führt in den Startordner der Anmeldung (sonst
 * stünde man im Wurzelverzeichnis des Servers, das oft nicht das eigene ist). */
int
panel_go (panel *p, const char *path)
{
    char np[NCN_PATH], start[NCN_PATH];

    snprintf (np, sizeof (np), "%s", path);
    if (vfs_is_ftp (np))
    {
        ftp_take_credentials (np);
        path_normalize (np);
        if (path_is_root (np))
        {
            if (ftp_start_path (np, start) != 0)
            {
                msg_error ("FTP", "%s\n%s", np, vfs_error ());
                return -1;
            }
            snprintf (np, sizeof (np), "%s", start);
        }
    }
    return panel_chdir (p, np);
}

/* ------------------------------------------------------------------ Auswahl */

void
panel_select_pattern (panel *p, const char *pattern, int select)
{
    int i;

    for (i = 0; i < p->n; i++)
    {
        if (strcmp (p->e[i].name, "..") == 0)
            continue;
        /* NC: Gray + wählt nur Dateien; Ordner nur, wenn das Muster passt und kein *.* ist */
        if ((p->e[i].attr & A_DIR) && (strcmp (pattern, "*.*") == 0 || strcmp (pattern, "*") == 0))
            continue;
        if (wildmatch_list (pattern, p->e[i].name))
            p->e[i].marked = (unsigned char) select;
    }
    recount (p);
}

void
panel_invert (panel *p)
{
    int i;

    for (i = 0; i < p->n; i++)
        if (!(p->e[i].attr & A_DIR))
            p->e[i].marked = !p->e[i].marked;
    recount (p);
}

void
panel_save_selection (panel *p)
{
    int i;

    for (i = 0; i < p->sel_saved_n; i++)
        free (p->sel_saved[i]);
    free (p->sel_saved);
    p->sel_saved = NULL;
    p->sel_saved_n = 0;
    if (p->nmarked == 0)
        return;
    p->sel_saved = xmalloc ((size_t) p->nmarked * sizeof (char *));
    for (i = 0; i < p->n; i++)
        if (p->e[i].marked)
            p->sel_saved[p->sel_saved_n++] = xstrdup (p->e[i].name);
    /* sortiert, damit das Zurückholen binär suchen kann */
    qsort (p->sel_saved, (size_t) p->sel_saved_n, sizeof (char *), cmp_names);
}

void
panel_restore_selection (panel *p)
{
    int i;

    /* Ohne gemerkte Auswahl nichts anfassen (sonst wären alle Markierungen weg) */
    if (p->sel_saved_n == 0)
    {
        msg_info ("Markierung wiederherstellen", "Es ist keine Auswahl gemerkt.\n"
                  "Gemerkt wird sie vor dem Kopieren, Verschieben und Löschen.");
        return;
    }
    for (i = 0; i < p->n; i++)
    {
        const char *key = p->e[i].name;

        p->e[i].marked = bsearch (&key, p->sel_saved, (size_t) p->sel_saved_n, sizeof (char *),
                                  cmp_names) != NULL;
    }
    recount (p);
}

/* ------------------------------------------------------------------ Zeichnen */

/* Anzeigename: lokale 8.3-Namen wie im NC (Dateien klein, Ordner groß) */
static void
disp_name (const panel *p, const fentry *e, char *out, size_t size)
{
    snprintf (out, size, "%s", e->name);
    if (cfg.lowercase && !vfs_is_net (p->path) && strcmp (e->name, "..") != 0)
    {
        if (e->attr & A_DIR)
        {
            /* lange Ordnernamen bleiben, wie sie auf der Platte stehen */
            if (dos_valid_83 (out))
                str_upper (out);
        }
        else
        {
            /* nur reine Großschreibung umwandeln (8.3), lange Namen bleiben */
            char up[NCN_NAMELEN];

            snprintf (up, sizeof (up), "%s", out);
            str_upper (up);
            if (strcmp (up, out) == 0)
                str_lower (out);
        }
    }
}

/* Name in ein Feld der Breite w: 8.3-Namen als "name    ext", sonst gekürzt mit '}' */
static void
fit_name (const char *name, int w, int dir, char *out)
{
    const char *dot = strrchr (name, '.');
    int len = (int) strlen (name);
    int base = dot != NULL && dot != name ? (int) (dot - name) : len;
    int extl = dot != NULL && dot != name ? len - base - 1 : 0;

    /* out fasst NCN_NAMELEN Bytes; bei zu schmalem Panel (w < 1) nichts zeichnen */
    if (w > NCN_NAMELEN - 1)
        w = NCN_NAMELEN - 1;
    if (w < 1)
    {
        out[0] = '\0';
        return;
    }
    memset (out, ' ', (size_t) w);
    out[w] = '\0';
    if (strcmp (name, "..") == 0)
    {
        memcpy (out, "..", (size_t) (w < 2 ? w : 2));
        return;
    }
    if (base <= 8 && extl <= 3 && w >= 12 && w < 16 && (dot == NULL || strchr (name, '.') == dot))
    {
        memcpy (out, name, (size_t) base);
        if (extl > 0)
            memcpy (out + 9, dot + 1, (size_t) extl);
        (void) dir;
        return;
    }
    if (len <= w)
        memcpy (out, name, (size_t) len);
    else
    {
        memcpy (out, name, (size_t) (w - 1));
        out[w - 1] = '}';
    }
}

/* Symbol vor dem Namen (nur im Grafikmodus gezeigt) */
static int
entry_icon (const fentry *e)
{
    static const char *const arc[] = { "zip", "7z", "rar", NULL }, *const prog[] = { "exe", "com", "bat", NULL };
    const char *dot = strrchr (e->name, '.');
    int i;

    if (e->attr & A_DIR)
        return ICON_DIR;
    if (dot != NULL)
    {
        for (i = 0; arc[i] != NULL; i++)
            if (strcasecmp (dot + 1, arc[i]) == 0)
                return ICON_ARCHIVE;
        for (i = 0; prog[i] != NULL; i++)
            if (strcasecmp (dot + 1, prog[i]) == 0)
                return ICON_PROGRAM;
    }
    return ICON_FILE;
}

/* Name eines Eintrags in ein Feld der Breite w ab Spalte c, im Grafikmodus
 * mit Symbol davor */
static void
put_name (int r, int c, int w, int a, const fentry *e, const char *name)
{
    char fit[NCN_NAMELEN];
    int iw = scr_icon_width ();

    if (w - iw < 8)
        iw = 0;                 /* zu schmal: lieber der Name */
    if (w > (int) sizeof (fit) - 1)
        w = (int) sizeof (fit) - 1;
    fit_name (name, w - iw, e->attr & A_DIR, fit);
    if (iw > 0)
        scr_fill (r, c, 1, iw, a, ' ');
    scr_putsn (r, c + iw, a, fit, w - iw);
    if (iw > 0 && strcmp (e->name, "..") != 0)
        scr_icon (r, c, entry_icon (e));
}

static int
entry_attr (const fentry *e, int is_cur)
{
    if (is_cur)
        return e->marked ? C_PANEL_CURSEL : C_PANEL_CUR;
    if (e->marked)
        return C_PANEL_SEL;
    return (e->attr & A_DIR) ? C_PANEL_DIR : C_PANEL;
}

static void
draw_title (panel *p, int is_active)
{
    char t[NCN_PATH + 4], shown[NCN_PATH];
    int inner = p->width - 2, len;
    const char *path = p->path;

    if (vfs_is_net (path) && path[2] == '\0')
        path = "//";
    len = (int) strlen (path);
    if (inner < 8)
        return;             /* kein Platz für einen Titel */
    if (len > inner - 4)
        snprintf (shown, sizeof (shown), "..%s", path + len - (inner - 6));
    else
        snprintf (shown, sizeof (shown), "%s", path);
    snprintf (t, sizeof (t), " %s ", shown);
    len = (int) strlen (t);
    scr_puts (panel_top, p->left + (p->width - len) / 2, is_active ? C_PANEL_TITLE : C_PANEL, t);
}

static void
draw_status_line (panel *p, int row)
{
    fentry *e = panel_current (p);
    int inner = p->width - 2, c = p->left + 1;
    char name[NCN_NAMELEN], fit[NCN_NAMELEN], sz[16], dt[12], tm[8], line[160];
    int namew = inner - 26;

    scr_fill (row, c, 1, inner, C_PANEL, ' ');
    if (e == NULL)
        return;
    disp_name (p, e, name, sizeof (name));
    if (namew < 1)
    {
        /* zu schmal für Größe und Datum: nur der Name */
        scr_putsn (row, c, C_PANEL, name, inner);
        return;
    }
    fit_name (name, namew, e->attr & A_DIR, fit);
    if (strcmp (e->name, "..") == 0)
        strcpy (sz, "\x10UP--DIR\x11");
    else if (e->attr & A_DIR)
        strcpy (sz, "\x10SUB-DIR\x11");
    else
        fmt_size (sz, e->size, 9);
    if (e->mtime != 0)
    {
        fmt_date (dt, e->mtime);
        fmt_time (tm, e->mtime);
    }
    else
        dt[0] = tm[0] = '\0';
    snprintf (line, sizeof (line), "%s %9s %8s %5s", fit, sz, dt, tm);
    scr_putsn (row, c, C_PANEL, line, inner);
}

static void
draw_list (panel *p, int is_active)
{
    int ncol = columns (p), rows = list_rows (), inner = p->width - 2;
    int colw, i, r0 = panel_top + 2, c0 = p->left + 1, k;

    if (ncol <= 0 || inner < 1)
        return;             /* unbekannte Ansicht oder kein Platz: nichts zeichnen */
    if (ncol == 1 && inner > 26)
    {
        /* Full: Name | Größe | Datum | Zeit (zu schmal dafür: nur Namen, siehe unten) */
        int namew = inner - 26;
        int sep1 = c0 + namew, sep2 = sep1 + 10, sep3 = sep2 + 9;

        scr_puts (panel_top + 1, c0 + (namew - 4) / 2, C_PANEL_HEAD, "Name");
        scr_puts (panel_top + 1, sep1 + 1 + (9 - (int) strlen (tr ("Größe"))) / 2, C_PANEL_HEAD, tr ("Größe"));
        scr_puts (panel_top + 1, sep2 + 1 + (8 - (int) strlen (tr ("Datum"))) / 2, C_PANEL_HEAD, tr ("Datum"));
        scr_puts (panel_top + 1, sep3 + 1, C_PANEL_HEAD, tr ("Zeit"));
        for (i = 0; i < rows + 1; i++)
        {
            scr_put (panel_top + 1 + i, sep1, C_PANEL, 0xB3);
            scr_put (panel_top + 1 + i, sep2, C_PANEL, 0xB3);
            scr_put (panel_top + 1 + i, sep3, C_PANEL, 0xB3);
        }
        for (i = 0; i < rows; i++)
        {
            int idx = p->top + i;
            fentry *e;
            char name[NCN_NAMELEN], sz[16], dt[12], tm[8];
            int a;

            if (idx >= p->n)
                break;
            e = &p->e[idx];
            a = entry_attr (e, is_active && idx == p->cur);
            disp_name (p, e, name, sizeof (name));
            put_name (r0 + i, c0, namew, a, e, name);
            if (strcmp (e->name, "..") == 0)
                strcpy (sz, "\x10UP--DIR\x11");
            else if (e->attr & A_DIR)
                strcpy (sz, "\x10SUB-DIR\x11");
            else
                fmt_size (sz, e->size, 9);
            if (e->mtime != 0)
            {
                fmt_date (dt, e->mtime);
                fmt_time (tm, e->mtime);
            }
            else
                dt[0] = tm[0] = '\0';
            if (is_active && idx == p->cur)
            {
                /* Cursorbalken über die ganze Zeile */
                scr_fill (r0 + i, sep1, 1, inner - namew, a, ' ');
            }
            {
                char b[16];

                snprintf (b, sizeof (b), "%9s", sz);
                scr_puts (r0 + i, sep1 + 1, (e->marked || (is_active && idx == p->cur)) ? a : C_PANEL, b);
                snprintf (b, sizeof (b), "%8s", dt);
                scr_puts (r0 + i, sep2 + 1, (e->marked || (is_active && idx == p->cur)) ? a : C_PANEL, b);
                snprintf (b, sizeof (b), "%5s", tm);
                scr_puts (r0 + i, sep3 + 1, (e->marked || (is_active && idx == p->cur)) ? a : C_PANEL, b);
            }
            if (is_active && idx == p->cur)
            {
                scr_put (r0 + i, sep1, a, 0xB3);
                scr_put (r0 + i, sep2, a, 0xB3);
                scr_put (r0 + i, sep3, a, 0xB3);
            }
        }
        return;
    }

    /* Brief/Wide: mehrere Spalten nur mit Namen */
    colw = (inner - (ncol - 1)) / ncol;
    if (colw < 1)
        return;
    for (k = 0; k < ncol; k++)
    {
        int cc = c0 + k * (colw + 1);

        scr_puts (panel_top + 1, cc + (colw - 4) / 2, C_PANEL_HEAD, "Name");
        if (k < ncol - 1)
            for (i = 0; i < rows + 1; i++)
                scr_put (panel_top + 1 + i, cc + colw, C_PANEL, 0xB3);
        for (i = 0; i < rows; i++)
        {
            int idx = p->top + k * rows + i;
            fentry *e;
            char name[NCN_NAMELEN];

            if (idx >= p->n)
                break;
            e = &p->e[idx];
            disp_name (p, e, name, sizeof (name));
            put_name (r0 + i, cc, colw, entry_attr (e, is_active && idx == p->cur), e, name);
        }
    }
}

static void
draw_info (panel *p, panel *other)
{
    int r = panel_top + 2, c = p->left + 3, w = p->width - 6, i, nfiles = 0;
    char line[160], a[24], b[24];
    unsigned long long tot = 0, fr = 0, total = 0, bytes = 0;

    scr_puts (panel_top + 1, p->left + (p->width - 10) / 2, C_PANEL_HEAD, "Information");
    snprintf (line, sizeof (line), "%s %s", NCN_NAME, NCN_VERSION);
    scr_putsn (r, c, C_PANEL, line, w);
    scr_putsn (r + 1, c, C_PANEL, tr ("Commander für Retro-DOS"), w);
    {
        extern unsigned long ncn_free_memory (void);
        unsigned long mem = ncn_free_memory ();

        fmt_size (a, mem, 15);
        snprintf (line, sizeof (line), "%15s Bytes Speicher", a);
        scr_putsn (r + 3, c, C_PANEL, line, w);
    }
    if (vfs_is_net (other->path))
    {
        extern int smbnet_running (void);

        snprintf (line, sizeof (line), "Netz: %s", smbnet_running () ? smb_my_ip () : tr ("nicht gestartet"));
        scr_putsn (r + 4, c, C_PANEL, line, w);
    }
    if (!path_is_root (other->path) || !vfs_is_net (other->path))
    {
        if (!info_cache.valid || strcmp (info_cache.path, other->path) != 0)
        {
            snprintf (info_cache.path, sizeof (info_cache.path), "%s", other->path);
            info_cache.ok = vfs_for (other->path)->freespace (other->path, &info_cache.fr,
                                                              &info_cache.total) == 0;
            info_cache.valid = 1;
        }
        if (info_cache.ok)
        {
            fr = info_cache.fr;
            total = info_cache.total;
            fmt_size (a, total, 15);
            fmt_size (b, fr, 15);
            snprintf (line, sizeof (line), "%15s Bytes gesamt", a);
            scr_putsn (r + 6, c, C_PANEL, line, w);
            snprintf (line, sizeof (line), "%15s Bytes frei", b);
            scr_putsn (r + 7, c, C_PANEL, line, w);
        }
    }
    for (i = 0; i < other->n; i++)
        if (!(other->e[i].attr & A_DIR))
        {
            nfiles++;
            bytes += other->e[i].size;
        }
    tot = bytes;
    fmt_size (a, tot, 15);
    snprintf (line, sizeof (line), "%5d Dateien mit %s Bytes", nfiles, a);
    scr_putsn (r + 9, c, C_PANEL, line, w);
    snprintf (line, sizeof (line), "in %s", other->path);
    scr_putsn (r + 10, c, C_PANEL, line, w);
    snprintf (line, sizeof (line), "Lange Namen: %s", vfs_lfn_mode (other->path));
    scr_putsn (r + 12, c, C_PANEL, line, w);
}

static void
draw_quick (panel *p, panel *other)
{
    fentry *e = panel_current (other);
    char path[NCN_PATH];
    const unsigned char *buf = quick_cache.buf;
    long n;
    int r = panel_top + 1, c = p->left + 1, w = p->width - 2, row, col, i;

    scr_puts (panel_top, p->left + (p->width - 12) / 2, C_PANEL, tr (" Schnellansicht "));
    if (e == NULL || (e->attr & A_DIR))
        return;
    if (path_join (path, other->path, e->name) != 0)
        return;
    if (!quick_cache.valid || strcmp (quick_cache.path, path) != 0 || quick_cache.size != e->size
        || quick_cache.mtime != e->mtime)
    {
        void *h = vfs_for (path)->open (path, 0);

        quick_cache.n = 0;
        if (h != NULL)
        {
            quick_cache.n = vfs_for (path)->read (h, quick_cache.buf, sizeof (quick_cache.buf));
            vfs_for (path)->close (h);
        }
        snprintf (quick_cache.path, sizeof (quick_cache.path), "%s", path);
        quick_cache.size = e->size;
        quick_cache.mtime = e->mtime;
        quick_cache.valid = 1;
    }
    n = quick_cache.n;
    row = 0;
    col = 0;
    for (i = 0; i < n && row < panel_h - 2; i++)
    {
        int ch = buf[i];

        if (ch == '\r')
            continue;
        if (ch == '\n')
        {
            row++;
            col = 0;
            continue;
        }
        if (ch == '\t')
        {
            col = (col + 8) & ~7;
            continue;
        }
        if (col < w)
            scr_put (r + row, c + col, C_PANEL, ch < 32 ? '.' : ch);
        col++;
    }
}

void
panel_draw (panel *p, int is_active)
{
    int inner = p->width - 2, rows = list_rows ();
    panel *other = (p == &pnl[0]) ? &pnl[1] : &pnl[0];

    if (!p->on)
        return;
    scr_fill (panel_top, p->left, panel_h, p->width, C_PANEL, ' ');
    scr_box (panel_top, p->left, panel_h, p->width, C_PANEL, 1);

    if (p->mode == PM_INFO)
    {
        draw_info (p, other);
        return;
    }
    if (p->mode == PM_QUICK)
    {
        draw_quick (p, other);
        return;
    }
    if (p->mode == PM_TREE)
    {
        tree_panel_draw (p, is_active);
        return;
    }

    /* Scrollen: Cursor sichtbar halten */
    {
        int pp = per_page (p);

        if (p->cur < p->top)
            p->top = p->cur;
        if (p->cur >= p->top + pp)
            p->top = p->cur - pp + 1;
        if (columns (p) > 1)
        {
            /* in Spaltenansichten bewegt NC die Seite spaltenweise */
            if (p->top > 0 && p->top + pp > p->n)
                p->top = p->n > pp ? p->n - pp : 0;
        }
        if (p->top < 0)
            p->top = 0;
    }
    draw_list (p, is_active);
    scr_hline (panel_top + 2 + rows, p->left, p->width, C_PANEL, 1, 1);
    draw_status_line (p, panel_top + 3 + rows);
    draw_title (p, is_active);

    /* Rollbalken auf dem rechten Rahmen (nur im Grafikmodus): Lage und
     * Anteil des sichtbaren Ausschnitts an der ganzen Liste */
    {
        int ncol = columns (p), visible = ncol * rows;

        if (scr_video && ncol > 0 && rows > 0 && p->n > visible)
        {
            int len = (int) ((long) visible * rows / p->n), start = (int) ((long) p->top * rows / p->n), i;

            if (len < 1)
                len = 1;
            if (start + len > rows)
                start = rows - len;
            for (i = 0; i < len; i++)
                scr_mark (panel_top + 2 + start + i, p->left + p->width - 1, ICON_THUMB);
        }
    }

    if (p->nmarked > 0)
    {
        char sz[24], t[80];
        int len;

        fmt_size (sz, p->msize, 15);
        snprintf (t, sizeof (t), p->nmarked == 1 ? " %s Bytes in %d markierter Datei "
                                 : " %s Bytes in %d markierten Dateien ", sz, p->nmarked);
        len = (int) strlen (t);
        if (len > inner)
            len = inner;
        scr_putsn (panel_top + 2 + rows, p->left + (p->width - len) / 2, C_PANEL_SEL, t, len);
    }
}

/* ------------------------------------------------------------------ Tasten */

static void
move_to (panel *p, int idx)
{
    if (idx >= p->n)
        idx = p->n - 1;
    if (idx < 0)
        idx = 0;
    p->cur = idx;
}

static void
enter_dir (panel *p, fentry *e)
{
    char np[NCN_PATH];

    if (strcmp (e->name, "..") == 0)
    {
        snprintf (np, sizeof (np), "%s", p->path);
        if (!path_parent (np, NULL))
            return;
    }
    else if (path_join (np, p->path, e->name) != 0)
    {
        msg_error ("Fehler", "Der Pfad wird zu lang:\n%s", e->name);
        return;
    }
    panel_chdir (p, np);
}

int
panel_key (panel *p, int key)
{
    int rows = list_rows (), ncol = columns (p);
    fentry *e = panel_current (p);

    if (p->mode == PM_INFO || p->mode == PM_QUICK)
        return 0;
    switch (key)
    {
    case K_UP: move_to (p, p->cur - 1); return 1;
    case K_DOWN: move_to (p, p->cur + 1); return 1;
    case K_HOME: move_to (p, 0); return 1;
    case K_END: move_to (p, p->n - 1); return 1;
    case K_PGUP:
        move_to (p, p->cur - (ncol > 1 ? per_page (p) : rows - 1));
        return 1;
    case K_PGDN:
        move_to (p, p->cur + (ncol > 1 ? per_page (p) : rows - 1));
        return 1;
    case K_LEFT:
        if (ncol > 1)
            move_to (p, p->cur - rows);
        else
            move_to (p, p->cur - (rows - 1));
        return 1;
    case K_RIGHT:
        if (ncol > 1)
            move_to (p, p->cur + rows);
        else
            move_to (p, p->cur + (rows - 1));
        return 1;
    case K_INS:
        if (e != NULL && strcmp (e->name, "..") != 0)
        {
            e->marked = !e->marked;
            recount (p);
        }
        move_to (p, p->cur + 1);
        return 1;
    case K_CPGUP:
        {
            char np[NCN_PATH];

            snprintf (np, sizeof (np), "%s", p->path);
            if (path_parent (np, NULL))
                panel_chdir (p, np);
        }
        return 1;
    case K_CPGDN:
        if (e != NULL && (e->attr & A_DIR))
            enter_dir (p, e);
        else if (e != NULL)
            panel_enter_archive (p, e);  /* jede Datei: vielleicht ist sie ein Archiv */
        return 1;
    case K_CTRL ('\\'):
        {
            char np[NCN_PATH];

            snprintf (np, sizeof (np), "%s", p->path);
            while (path_parent (np, NULL))
                ;
            panel_chdir (p, np);
        }
        return 1;
    case K_CTRL ('r'):
        panel_read (p, NULL);
        return 1;
    case K_ENTER:
        if (e != NULL && (e->attr & A_DIR))
        {
            enter_dir (p, e);
            return 1;
        }
        return 0;
    }
    return 0;
}

/* ------------------------------------------------------------------ Maus */

int
panel_contains (const panel *p, int row, int col)
{
    return p->on && row >= panel_top && row < panel_top + panel_h && col >= p->left && col < p->left + p->width;
}

/* Eintrag an einer Bildschirmzelle (Aufteilung wie draw_list); -1 = keiner */
static int
panel_hit (const panel *p, int row, int col)
{
    int rows = list_rows (), ncol = columns (p), inner = p->width - 2;
    int r0 = panel_top + 2, c0 = p->left + 1, k = 0, idx;

    if (ncol <= 0 || row < r0 || row >= r0 + rows || col < c0 || col >= c0 + inner)
        return -1;
    if (!(ncol == 1 && inner > 26))
    {
        int colw = (inner - (ncol - 1)) / ncol;

        if (colw < 1)
            return -1;
        k = (col - c0) / (colw + 1);
        if (k >= ncol)
            k = ncol - 1;
    }
    idx = p->top + k * rows + (row - r0);
    return idx < p->n ? idx : -1;
}

/* Klick im Panel: Links setzt den Cursor, ein Doppelklick wirkt wie Enter;
 * rechts markiert (wie Ins), mit gedrückter Taste auch mehrere. */
int
panel_mouse (panel *p)
{
    static int last = -1;       /* zuletzt mit der rechten Taste berührter Eintrag */
    int idx;

    if (p->mode == PM_TREE)
    {
        if (mouse.button == 1)
            tree_panel_click (p, mouse.row);
        return 1;
    }
    idx = panel_hit (p, mouse.row, mouse.col);
    if (idx < 0)
        return 0;
    if (mouse.button == 2)
    {
        fentry *e = &p->e[idx];

        if (mouse.event == ME_DRAG && idx == last)
            return 1;
        last = idx;
        p->cur = idx;
        if (strcmp (e->name, "..") != 0)
        {
            e->marked = !e->marked;
            recount (p);
        }
        return 1;
    }
    if (mouse.event == ME_DBL && idx == p->cur)
        return 2;
    p->cur = idx;
    return 1;
}

/* Schnellsuche (Alt+Buchstabe): Cursor auf den ersten passenden Namen */
int
panel_find_prefix (panel *p, const char *prefix, int from)
{
    int i, len = (int) strlen (prefix);

    if (p->mode == PM_TREE)
        return tree_panel_find (p, prefix, from);

    for (i = 0; i < p->n; i++)
    {
        int idx = (from + i) % p->n;

        if (str_nicmp (p->e[idx].name, prefix, (size_t) len) == 0)
        {
            p->cur = idx;
            return 1;
        }
    }
    return 0;
}

int
panel_top_row (void)
{
    return panel_top;
}

int
panel_height (void)
{
    return panel_h;
}
