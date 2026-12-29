/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Verzeichnisbaum: das Tree-Panel (Left/Right > Tree) und der NCD tree
 * (Alt-F10).
 *
 * Der Baum eines Laufwerks, einer Freigabe, eines FTP-Servers oder eines
 * Archivs wird beim ersten Gebrauch ganz gelesen (Esc bricht ab, der Baum
 * ist dann unvollständig) und bleibt im Speicher, bis NCN selbst einen Ordner
 * anlegt, löscht oder umbenennt, ein fremdes Programm lief oder der Benutzer
 * neu lesen lässt (Strg-R im Panel, F2 im NCD tree).
 *
 * Das Tree-Panel hat keine Dateiliste: Sein Pfad ist der Ordner unter dem
 * Baum-Cursor, und das andere Panel zeigt dessen Dateien. Wer im anderen
 * Panel den Ordner wechselt, bewegt den Baum-Cursor mit. Dateibefehle (F5,
 * F6, F8, Attribute, Packen) gelten im Baum dem Ordner unter dem Cursor, F7
 * legt darin einen Ordner an (main.c, tree_cmd); Enter wechselt ins
 * Datei-Panel.
 */
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

#define TREE_MAX 4000           /* so viele Ordner höchstens */
#define TREE_DEPTH 32           /* so tief höchstens (Schutz vor Schleifen über Verweise) */
#define TREE_SLOTS 2            /* Bäume im Speicher: je Panel einer */

typedef struct
{
    char *name;                 /* Ordnername; bei der Wurzel leer (dort gilt root) */
    int parent;                 /* Index des Elternordners, -1 = Wurzel */
    short depth;
    unsigned char last;         /* letzter Ordner in seinem Elternordner */
} tnode;

typedef struct
{
    char root[NCN_PATH];
    tnode *n;                   /* in Anzeigereihenfolge: Ordner, dann seine Unterordner */
    int count, cap;
    int partial;                /* abgebrochen oder zu groß */
    int valid;                  /* 0 = vor dem nächsten Gebrauch neu lesen */
    unsigned long used;
} dirtree;

static dirtree slots[TREE_SLOTS];
static unsigned long tick;
static int scan_abort;

int tree_busy;

/* Pfad, mit dem das Tree-Panel und das andere Panel zuletzt abgeglichen wurden */
static char linked[2][NCN_PATH];

static int
same_path (const char *a, const char *b)
{
    return vfs_is_ftp (a) ? strcmp (a, b) == 0 : str_icmp (a, b) == 0;
}

static int
same_name (const char *path, const char *a, const char *b)
{
    return vfs_is_ftp (path) ? strcmp (a, b) == 0 : str_icmp (a, b) == 0;
}

static int
is_list (const panel *p)
{
    return p->on && (p->mode == PM_BRIEF || p->mode == PM_FULL || p->mode == PM_WIDE);
}

/* Wurzel des Baums, zu dem path gehört: "C:\", "//server/freigabe",
 * "ftp://server", im Archiv "C:\X.ZIP::" */
void
tree_root_of (const char *path, char *root)
{
    char prev[NCN_PATH];

    snprintf (root, NCN_PATH, "%s", path);
    for (;;)
    {
        snprintf (prev, sizeof (prev), "%s", root);
        if (!path_parent (root, NULL))
            return;
        /* nicht aus dem Archiv heraus und nicht in die Liste der Freigaben */
        if ((vfs_is_arc (prev) && !vfs_is_arc (root)) || vfs_is_share_list (root))
        {
            snprintf (root, NCN_PATH, "%s", prev);
            return;
        }
    }
}

void
tree_invalidate (void)
{
    int i;

    for (i = 0; i < TREE_SLOTS; i++)
        slots[i].valid = 0;
}

static void
tree_free (dirtree *t)
{
    int i;

    for (i = 0; i < t->count; i++)
        free (t->n[i].name);
    free (t->n);
    memset (t, 0, sizeof (*t));
}

static int
add_node (dirtree *t, const char *name, int parent, int depth)
{
    char *copy;

    if (t->count == t->cap)
    {
        int nc = t->cap > 0 ? t->cap * 2 : 64;
        tnode *nn = (tnode *) realloc (t->n, (size_t) nc * sizeof (tnode));

        if (nn == NULL)
            return -1;
        t->n = nn;
        t->cap = nc;
    }
    copy = strdup (name);
    if (copy == NULL)
        return -1;
    t->n[t->count].name = copy;
    t->n[t->count].parent = parent;
    t->n[t->count].depth = (short) depth;
    t->n[t->count].last = 0;
    return t->count++;
}

static int
cmp_names (const void *a, const void *b)
{
    return str_icmp (*(char *const *) a, *(char *const *) b);
}

/* Unterordner von path (Knoten me) anhängen, mit allem darunter */
static void
scan (dirtree *t, int me, const char *path, int depth)
{
    fentry *e = NULL;
    char **names = NULL;
    int n = 0, nd = 0, i, lastk = -1;

    if (scan_abort)
        return;
    while (kbd_hit ())
        if (kbd_get () == K_ESC)
        {
            scan_abort = 1;
            t->partial = 1;
            return;
        }
    if (t->count >= 16 && (t->count & 7) == 0)
    {
        char msg[80];

        snprintf (msg, sizeof (msg), "%d Ordner gelesen ...  Esc bricht ab", t->count);
        msg_status ("Verzeichnisbaum", msg);
    }
    if (vfs_for (path)->list (path, &e, &n) != 0)
        return;                 /* nicht lesbar: steht ohne Unterordner im Baum */
    for (i = 0; i < n; i++)
        if ((e[i].attr & A_DIR) && strcmp (e[i].name, ".") != 0 && strcmp (e[i].name, "..") != 0
            && (cfg.show_hidden || !(e[i].attr & (A_HIDDEN | A_SYSTEM))))
            nd++;
    if (nd > 0)
        names = (char **) calloc ((size_t) nd, sizeof (char *));
    if (names != NULL)
    {
        int k = 0;

        for (i = 0; i < n; i++)
            if ((e[i].attr & A_DIR) && strcmp (e[i].name, ".") != 0 && strcmp (e[i].name, "..") != 0
                && (cfg.show_hidden || !(e[i].attr & (A_HIDDEN | A_SYSTEM))))
                names[k++] = strdup (e[i].name);
    }
    else if (nd > 0)
        t->partial = 1;
    free (e);                   /* die Liste nicht über die Unterordner hinweg festhalten */
    if (names == NULL)
        return;
    qsort (names, (size_t) nd, sizeof (char *), cmp_names);
    for (i = 0; i < nd; i++)
    {
        char sub[NCN_PATH];
        int k;

        if (names[i] == NULL || scan_abort)
            t->partial = 1;
        else if (t->count >= TREE_MAX || depth + 1 > TREE_DEPTH || (k = add_node (t, names[i], me, depth + 1)) < 0)
            t->partial = 1;
        else
        {
            lastk = k;
            if (path_join (sub, path, names[i]) == 0)
                scan (t, k, sub, depth + 1);
        }
        free (names[i]);
    }
    free (names);
    if (lastk >= 0)
        t->n[lastk].last = 1;
}

/* Baum zu path; rescan: auch einen vorhandenen neu lesen. NULL = kein Speicher. */
static dirtree *
tree_get (const char *path, int rescan)
{
    char root[NCN_PATH];
    dirtree *t = NULL;
    int i;

    tree_root_of (path, root);
    for (i = 0; i < TREE_SLOTS; i++)
        if (slots[i].n != NULL && same_path (slots[i].root, root))
            t = &slots[i];
    if (t != NULL && t->valid && !rescan)
    {
        t->used = ++tick;
        return t;
    }
    if (t == NULL)
    {
        /* freier Platz, sonst der am längsten nicht benutzte */
        t = &slots[0];
        for (i = 1; i < TREE_SLOTS; i++)
            if (t->n != NULL && (slots[i].n == NULL || slots[i].used < t->used))
                t = &slots[i];
    }
    tree_free (t);
    snprintf (t->root, sizeof (t->root), "%s", root);
    if (add_node (t, "", -1, 0) < 0)
    {
        tree_free (t);
        return NULL;
    }
    t->n[0].last = 1;
    scan_abort = 0;
    scan (t, 0, root, 0);
    t->valid = 1;
    t->used = ++tick;
    return t;
}

static void
node_path (const dirtree *t, int i, char *out)
{
    char par[NCN_PATH];

    if (i <= 0 || i >= t->count)
    {
        snprintf (out, NCN_PATH, "%s", t->root);
        return;
    }
    node_path (t, t->n[i].parent, par);
    if (path_join (out, par, t->n[i].name) != 0)
        snprintf (out, NCN_PATH, "%s", par);
}

/* Knoten zu path; gibt es den Ordner im Baum nicht, der tiefste bekannte darüber */
static int
tree_find (const dirtree *t, const char *path)
{
    size_t rl = strlen (t->root);
    const char *p;
    int cur = 0;

    if (strlen (path) < rl || (vfs_is_ftp (path) ? strncmp (path, t->root, rl) : str_nicmp (path, t->root, rl)) != 0)
        return 0;
    p = path + rl;
    for (;;)
    {
        char comp[NCN_NAMELEN];
        size_t len;
        int i, found = -1;

        while (*p == '\\' || *p == '/')
            p++;
        if (*p == '\0')
            break;
        len = strcspn (p, "\\/");
        if (len >= sizeof (comp))
            break;
        memcpy (comp, p, len);
        comp[len] = '\0';
        for (i = cur + 1; i < t->count && t->n[i].depth > t->n[cur].depth; i++)
            if (t->n[i].parent == cur && same_name (path, comp, t->n[i].name))
            {
                found = i;
                break;
            }
        if (found < 0)
            break;
        cur = found;
        p += len;
    }
    return cur;
}

/* Nächster Ordner ab from (einschließlich), dessen Name mit prefix beginnt; -1 = keiner */
static int
tree_search (const dirtree *t, const char *prefix, int from)
{
    size_t pl = strlen (prefix);
    int k;

    for (k = 0; k < t->count; k++)
    {
        int i = (from + k) % t->count;

        if (i > 0 && str_nicmp (t->n[i].name, prefix, pl) == 0)
            return i;
    }
    return -1;
}

/* ------------------------------------------------------------------ Zeichnen */

/* Linien vor dem Namen (zwei Spalten je Ebene); liefert die Länge */
static int
row_prefix (const dirtree *t, int i, char *out)
{
    int d = t->n[i].depth, k, a = i, len = 2 * d;

    out[len] = '\0';
    if (d == 0)
        return 0;
    out[len - 2] = (char) (t->n[i].last ? 0xC0 : 0xC3);
    out[len - 1] = (char) 0xC4;
    for (k = d - 1; k >= 1; k--)
    {
        a = t->n[a].parent;     /* Vorfahr auf Ebene k */
        out[2 * (k - 1)] = (char) (t->n[a].last ? ' ' : 0xB3);
        out[2 * (k - 1) + 1] = ' ';
    }
    return len;
}

static const char *
node_name (const dirtree *t, int i)
{
    return i == 0 ? t->root : t->n[i].name;
}

/* Sichtbaren Ausschnitt so legen, dass cur darin steht */
static void
keep_visible (int cur, int *top, int rows, int count)
{
    if (cur < *top)
        *top = cur;
    if (cur >= *top + rows)
        *top = cur - rows + 1;
    if (*top + rows > count)
        *top = count > rows ? count - rows : 0;
    if (*top < 0)
        *top = 0;
}

static void
draw_rows (const dirtree *t, int cur, int top, int r, int c, int rows, int w, int a_line, int a_name, int a_cur)
{
    char pre[2 * TREE_DEPTH + 4];
    int y, shift;

    /* tiefe Äste: so weit nach links schieben, dass der Name unter dem Cursor passt */
    shift = row_prefix (t, cur, pre) + (int) strlen (node_name (t, cur)) + 1 - w;
    if (shift < 0)
        shift = 0;
    for (y = 0; y < rows; y++)
    {
        int i = top + y, pl, start;
        const char *name;

        scr_fill (r + y, c, 1, w, a_line, ' ');
        if (i >= t->count)
            continue;
        pl = row_prefix (t, i, pre);
        name = node_name (t, i);
        if (shift < pl)
            scr_putsn (r + y, c, a_line, pre + shift, pl - shift < w ? pl - shift : w);
        start = pl - shift;
        if (start < 0)
        {
            name += (size_t) -start < strlen (name) ? -start : (int) strlen (name);
            start = 0;
        }
        if (start < w && *name != '\0')
        {
            int nl = (int) strlen (name);

            if (nl > w - start)
                nl = w - start;
            scr_putsn (r + y, c + start, i == cur ? a_cur : a_name, name, nl);
        }
    }
}

/* ------------------------------------------------------------------ Tree-Panel */

/* Vor jedem Bildaufbau: Tree-Panels und ihr Nachbar zeigen denselben Ordner.
 * Hat sich der Pfad des Tree-Panels geändert (Baum-Cursor, Laufwerkswahl, cd),
 * folgt das andere Panel; sonst folgt der Baum dem anderen Panel. */
void
tree_sync (void)
{
    int k;

    if (tree_busy)
        return;                 /* das Panel trägt gerade die Liste für einen Dateibefehl */
    for (k = 0; k < 2; k++)
    {
        panel *p = &pnl[k], *o = &pnl[1 - k];
        dirtree *t;

        if (p->mode != PM_TREE || !p->on)
        {
            linked[k][0] = '\0';
            continue;
        }
        if (p->n > 0 || p->e != NULL)
        {
            free (p->e);        /* ein Baum hat keine Dateiliste */
            p->e = NULL;
            p->n = 0;
            p->nmarked = 0;
            p->msize = 0;
        }
        if (is_list (o) && !same_path (p->path, o->path))
        {
            if (linked[k][0] != '\0' && !same_path (p->path, linked[k]))
            {
                /* Der Baum ist gewandert. Solange noch Tasten warten, den
                 * Ordner drüben nicht lesen (im Netz kostet das je Schritt). */
                if (kbd_hit ())
                    goto cursor;
                if (panel_chdir (o, p->path) != 0)
                {
                    tree_invalidate ();     /* den Ordner gibt es nicht mehr */
                    snprintf (p->path, sizeof (p->path), "%s", o->path);
                }
            }
            else
                snprintf (p->path, sizeof (p->path), "%s", o->path);
        }
        snprintf (linked[k], sizeof (linked[k]), "%s", p->path);
    cursor:
        t = tree_get (p->path, 0);
        p->cur = t != NULL ? tree_find (t, p->path) : 0;
    }
}

void
tree_panel_draw (panel *p, int is_active)
{
    dirtree *t = tree_get (p->path, 0);
    int r = panel_top_row () + 1, rows = panel_height () - 2, inner = p->width - 2;
    const char *title = tr (" Baum ");

    if (t == NULL)
        return;
    if (t->partial)
        title = tr (" Baum (unvollständig) ");
    scr_puts (panel_top_row (), p->left + (p->width - (int) strlen (title)) / 2,
              is_active ? C_PANEL_TITLE : C_PANEL, title);
    if (p->cur >= t->count)
        p->cur = 0;
    keep_visible (p->cur, &p->top, rows, t->count);
    draw_rows (t, p->cur, p->top, r, p->left + 1, rows, inner, C_PANEL, C_PANEL_DIR,
               is_active ? C_PANEL_CUR : C_PANEL_SEL);
}

/* Baum-Cursor auf Knoten i: Der Pfad des Panels wandert, tree_sync zieht das
 * andere Panel nach. */
static void
panel_goto (panel *p, const dirtree *t, int i)
{
    if (i < 0)
        i = 0;
    if (i >= t->count)
        i = t->count - 1;
    node_path (t, i, p->path);
    p->cur = i;
}

int
tree_panel_key (panel *p, int key)
{
    dirtree *t = tree_get (p->path, 0);
    int rows = panel_height () - 2, cur;

    if (t == NULL)
        return 0;
    cur = tree_find (t, p->path);
    switch (key)
    {
    case K_UP: panel_goto (p, t, cur - 1); return 1;
    case K_DOWN: panel_goto (p, t, cur + 1); return 1;
    case K_PGUP: panel_goto (p, t, cur - (rows - 1)); return 1;
    case K_PGDN: panel_goto (p, t, cur + (rows - 1)); return 1;
    case K_HOME: case K_CTRL ('\\'): panel_goto (p, t, 0); return 1;
    case K_END: panel_goto (p, t, t->count - 1); return 1;
    case K_LEFT: case K_CPGUP:
        if (cur > 0)
            panel_goto (p, t, t->n[cur].parent);
        return 1;
    case K_RIGHT: case K_CPGDN:
        if (cur + 1 < t->count && t->n[cur + 1].parent == cur)
            panel_goto (p, t, cur + 1);
        return 1;
    case K_CTRL ('r'):
        tree_invalidate ();
        return 1;
    case K_ENTER:
        /* weiter im Datei-Panel, das diesen Ordner zeigt */
        if (is_list (&pnl[0]) || is_list (&pnl[1]))
            active = is_list (&pnl[0]) ? 0 : 1;
        return 1;
    }
    return 0;
}

/* Mausklick auf eine Zeile des Baums */
void
tree_panel_click (panel *p, int row)
{
    dirtree *t = tree_get (p->path, 0);
    int i = p->top + row - (panel_top_row () + 1);

    if (t != NULL && row > panel_top_row () && i >= 0 && i < t->count)
        panel_goto (p, t, i);
}

/* Schnellsuche (Alt+Buchstabe) im Tree-Panel; 1 = gefunden */
int
tree_panel_find (panel *p, const char *prefix, int from)
{
    dirtree *t = tree_get (p->path, 0);
    int i;

    if (t == NULL)
        return 0;
    i = tree_search (t, prefix, from < t->count ? from : 0);
    if (i < 0)
        return 0;
    panel_goto (p, t, i);
    return 1;
}

/* ------------------------------------------------------------------ NCD tree */

/* Alt-F10: Baum im Fenster, Buchstaben suchen den Ordner, Enter wechselt
 * dorthin. 1 = path (NCN_PATH Bytes) ist der gewählte Ordner. */
int
ncd_tree (char *path)
{
    dirtree *t = tree_get (path, 0);
    unsigned short *save;
    char pat[32] = "";
    int cur, top = 0, w = scr_cols - 12, h = scr_rows - 4, r, c, rows, inner, rc = 0;

    if (t == NULL)
    {
        msg_error ("NCD-Baum", "Zu wenig Speicher für den Verzeichnisbaum.");
        return 0;
    }
    if (w > 66)
        w = 66;
    r = (scr_rows - h) / 2;
    c = (scr_cols - w) / 2;
    rows = h - 5;
    inner = w - 6;
    cur = tree_find (t, path);
    scr_save (&save);
    for (;;)
    {
        char line[160], full[NCN_PATH];
        const char *title = t->partial ? tr (" NCD-Baum (unvollständig) ") : tr (" NCD-Baum ");
        int key, plen = (int) strlen (pat);

        scr_fill (r, c, h, w, C_DLG, ' ');
        scr_box (r, c + 1, h, w - 2, C_DLG, 1);
        scr_shadow (r, c, h, w);
        scr_puts (r, c + (w - (int) strlen (title)) / 2, C_DLG, title);
        keep_visible (cur, &top, rows, t->count);
        draw_rows (t, cur, top, r + 1, c + 3, rows, inner, C_DLG, C_DLG, C_DLG_BTNSEL);
        scr_hline (r + 1 + rows, c + 1, w - 2, C_DLG, 1, 1);
        node_path (t, cur, full);
        scr_putsn (r + 2 + rows, c + 3, C_DLG, full, inner);
        snprintf (line, sizeof (line), "Suche: %-12s Enter Wechseln  F2 Neu lesen  Esc", pat);
        scr_putsn (r + 3 + rows, c + 3, C_DLG, line, inner);
        scr_cursor (r + 3 + rows, c + 3 + 7 + plen);
        scr_flush ();
        key = kbd_get ();
        if (key == K_MOUSE)
        {
            /* Klick setzt den Cursor, Doppelklick wechselt in den Ordner */
            int i = top + mouse.row - (r + 1);

            if (mouse.button != 1 || mouse.row <= r || mouse.row > r + rows || mouse.col < c + 3
                || mouse.col >= c + 3 + inner || i >= t->count)
                continue;
            if (mouse.event == ME_DBL && i == cur)
            {
                node_path (t, cur, path);
                rc = 1;
                goto done;
            }
            cur = i;
            pat[0] = '\0';
            continue;
        }
        switch (key)
        {
        case K_UP: cur--; pat[0] = '\0'; break;
        case K_DOWN: cur++; pat[0] = '\0'; break;
        case K_PGUP: cur -= rows - 1; pat[0] = '\0'; break;
        case K_PGDN: cur += rows - 1; pat[0] = '\0'; break;
        case K_HOME: cur = 0; pat[0] = '\0'; break;
        case K_END: cur = t->count - 1; pat[0] = '\0'; break;
        case K_LEFT:
            if (cur > 0)
                cur = t->n[cur].parent;
            pat[0] = '\0';
            break;
        case K_RIGHT:
            if (cur + 1 < t->count && t->n[cur + 1].parent == cur)
                cur++;
            pat[0] = '\0';
            break;
        case K_TAB:             /* nächster Treffer */
            if (plen > 0)
            {
                int i = tree_search (t, pat, (cur + 1) % t->count);

                if (i >= 0)
                    cur = i;
            }
            break;
        case K_BS:
            if (plen > 0)
                pat[plen - 1] = '\0';
            break;
        case K_F (2):
            node_path (t, cur, full);
            t = tree_get (full, 1);
            if (t == NULL)
                goto done;
            cur = tree_find (t, full);
            pat[0] = '\0';
            break;
        case K_ENTER:
            node_path (t, cur, path);
            rc = 1;
            goto done;
        case K_ESC: case K_F (10):
            goto done;
        default:
            if (key > ' ' && key < 256 && plen + 1 < (int) sizeof (pat))
            {
                int i;

                pat[plen] = (char) key;
                pat[plen + 1] = '\0';
                i = tree_search (t, pat, cur);
                if (i >= 0)
                    cur = i;
                else
                    pat[plen] = '\0';   /* so heißt kein Ordner */
            }
            break;
        }
        if (cur < 0)
            cur = 0;
        if (cur >= t->count)
            cur = t->count - 1;
    }
done:
    scr_cursor (-1, 0);
    scr_restore (save);
    return rc;
}
