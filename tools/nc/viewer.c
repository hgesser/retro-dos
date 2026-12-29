/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * F3: Betrachter für alle Dateien (Text, mit oder ohne Umbruch). Liest die
 * Datei blockweise über die Dateisystem-Schicht (lokal oder Freigabe), große
 * Dateien gehen also auch. F4 wechselt an derselben Stelle in die HexView
 * (hiew.c: Hex, Disassembler, Kopfdaten, Bearbeiten).
 *
 * Der Inhalt ist beliebig (auch Binärdateien ohne ein einziges Zeilenende):
 * keine Schleife hängt nur vom Dateiinhalt ab. Eine Zeile gilt nach LINE_MAX
 * Bytes als beendet, und gezeichnet wird nur bis zum rechten Rand.
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

#include "vfile.h"

#define LINE_MAX_BYTES 65536    /* längere Zeilen werden hier geteilt */
#define ROWS_MAX 64

typedef struct
{
    vfile f;
    char path[NCN_PATH];
    long long top;          /* erstes Byte auf dem Schirm */
    int wrap, left;         /* left: waagrecht verschoben (ohne Umbruch) */
    int rows, cols;
    long long found;        /* letzter Suchtreffer */
    int found_len;
    char search[80];
} viewer;

/* Position hinter dem nächsten LF ab off, spätestens nach LINE_MAX_BYTES
 * (oder am Dateiende). Sucht im Blockpuffer. */
static long long
lf_after (viewer *v, long long off)
{
    long long end = off + LINE_MAX_BYTES;

    if (end > v->f.size)
        end = v->f.size;
    while (off < end)
    {
        int avail;
        const unsigned char *b = vf_ptr (&v->f, off, &avail), *q;

        if (b == NULL)
            break;          /* nicht lesbar: hier endet die Zeile */
        if ((long long) avail > end - off)
            avail = (int) (end - off);
        q = memchr (b, '\n', (size_t) avail);
        if (q != NULL)
            return off + (long long) (q - b) + 1;
        off += avail;
    }
    return off;
}

/* Anfang der Zeile, zu der das Byte vor "off" gehört: hinter dem letzten LF
 * vor off, höchstens LINE_MAX_BYTES zurück. Sucht rückwärts im Blockpuffer. */
static long long
line_start (viewer *v, long long off)
{
    long long lo, p = off;

    if (p > v->f.size)
        p = v->f.size;
    lo = p > LINE_MAX_BYTES ? p - LINE_MAX_BYTES : 0;
    while (p > lo)
    {
        long long base = (p - 1) - (p - 1) % BLK;
        int avail, i, n;
        const unsigned char *b;

        if (base < lo)
            base = lo;
        n = (int) (p - base);
        b = vf_ptr (&v->f, base, &avail);
        if (b == NULL || avail < n)
            return p;       /* davor nicht lesbar */
        for (i = n - 1; i >= 0; i--)
            if (b[i] == '\n')
                return base + i + 1;
        p = base;
    }
    return p;
}

/* Ende der Zeile ab off (Umbruch bei width), liefert Beginn der nächsten */
static long long
next_line (viewer *v, long long off)
{
    int col = 0, c;
    long long end = off + LINE_MAX_BYTES;

    if (!v->wrap)
        return lf_after (v, off);
    while (off < end && (c = vf_get (&v->f, off)) >= 0)
    {
        off++;
        if (c == '\n')
            break;
        if (c == '\r')
            continue;
        col = (c == '\t') ? (col + 8) & ~7 : col + 1;
        if (col >= v->cols)
        {
            /* Zeilenende direkt nach dem Umbruch mitnehmen */
            int n = vf_get (&v->f, off);

            if (n == '\r' && vf_get (&v->f, off + 1) == '\n')
                off += 2;
            else if (n == '\n')
                off++;
            break;
        }
    }
    return off;
}

/* Beginn der Bildschirmzeile n Zeilen über off. Je Textzeile wird einmal
 * rückwärts der Anfang gesucht und einmal vorwärts umbrochen, egal wie
 * viele Teilstücke gebraucht werden. */
static long long
rows_up (viewer *v, long long off, int n)
{
    long long ring[ROWS_MAX];

    if (n > ROWS_MAX)
        n = ROWS_MAX;
    while (n > 0 && off > 0)
    {
        long long ls = line_start (v, off - 1), p = ls;
        int cnt = 0;

        if (!v->wrap)
        {
            off = ls;
            n--;
            continue;
        }
        /* mit Umbruch: Teilstücke der Zeile vor off abzählen, die letzten merken */
        while (p < off)
        {
            long long nx = next_line (v, p);

            ring[cnt++ % ROWS_MAX] = p;
            if (nx <= p)
                break;
            p = nx;
        }
        if (cnt >= n)
            return ring[(cnt - n) % ROWS_MAX];
        n -= cnt;
        off = ls;
    }
    return off;
}

static void
draw (viewer *v)
{
    int r;
    long long off = v->top;
    char head[NCN_PATH + 80], info[64];

    scr_fill (0, 0, 1, scr_cols, C_VIEW_BAR, ' ');
    snprintf (info, sizeof (info), "Umbr. %lld/%lld %3d%%",
              v->top, v->f.size, v->f.size > 0 ? (int) (v->top * 100 / v->f.size) : 100);
    if (!v->wrap)
        snprintf (info, sizeof (info), "Sp. %d  %lld/%lld %3d%%", v->left, v->top, v->f.size,
                  v->f.size > 0 ? (int) (v->top * 100 / v->f.size) : 100);
    snprintf (head, sizeof (head), "Ansehen: %s", v->path);
    scr_putsn (0, 0, C_VIEW_BAR, head, scr_cols - (int) strlen (info) - 1);
    scr_puts (0, scr_cols - (int) strlen (info), C_VIEW_BAR, info);
    scr_fill (1, 0, v->rows, scr_cols, C_VIEW, ' ');

    for (r = 0; r < v->rows; r++)
    {
        int col = 0, ch;
        long long p = off, end = off + LINE_MAX_BYTES;

        if (off >= v->f.size)
            break;
        while (p < end && (ch = vf_get (&v->f, p)) >= 0 && ch != '\n')
        {
            int attr = (v->found >= 0 && p >= v->found && p < v->found + v->found_len)
                       ? C_VIEW_BAR : C_VIEW;

            p++;
            if (ch == '\r')
                continue;
            if (ch == '\t')
                col = (col + 8) & ~7;
            else
            {
                if (!v->wrap)
                {
                    if (col - v->left >= 0)
                        scr_put (1 + r, col - v->left, attr, ch);
                }
                else
                    scr_put (1 + r, col, attr, ch);
                col++;
            }
            /* rechts vom Rand ist nichts zu sehen */
            if (v->wrap ? col >= v->cols : col - v->left >= scr_cols)
                break;
        }
        off = next_line (v, off);
    }

    {
        static const char *keys[10] = { "Hilfe", "", "Beend.", "HexView", "GeheZu", "", "Suche", "", "", "Beend." };
        int i, w = scr_cols / 10, row = scr_rows - 1;

        scr_fill (row, 0, 1, scr_cols, C_KEYNUM, ' ');
        for (i = 0; i < 10; i++)
        {
            char num[4];
            const char *t = tr (keys[i]);

            if (i == 1)
                t = v->wrap ? tr ("o.Umbr") : tr ("Umbr.");
            snprintf (num, sizeof (num), "%d", i + 1);
            scr_puts (row, i * w, C_KEYNUM, num);
            /* "HexView" ist 7 Zeichen lang und darf die Lücke nutzen */
            scr_putsn (row, i * w + (int) strlen (num), C_KEYTXT, t,
                       w - (int) strlen (num) - (i < 9 && (int) strlen (t) < w - 1 - (int) strlen (num)));
        }
    }
    /* erst nach dem Zeichnen ist bekannt, ob alles lesbar war */
    if (vf_take_error (&v->f))
        scr_puts (0, scr_cols > 40 ? scr_cols / 2 - 6 : 0, C_ERR, tr (" Lesefehler "));
    scr_cursor (-1, 0);
}

static void
go_end (viewer *v)
{
    v->top = rows_up (v, v->f.size, v->rows);
}

static void
line_down (viewer *v, int n)
{
    while (n-- > 0)
    {
        long long nt = next_line (v, v->top);

        if (nt >= v->f.size || nt <= v->top)
            break;
        v->top = nt;
    }
}

static void
line_up (viewer *v, int n)
{
    v->top = rows_up (v, v->top, n);
}

/* Suche (Groß/Klein egal) ab from im Blockpuffer; -1 = nicht gefunden,
 * -2 = mit Esc abgebrochen */
static long long
find_text (viewer *v, long long from, const char *s)
{
    static unsigned char up[256];
    int len = (int) strlen (s), i;
    long long p = from < 0 ? 0 : from, last = v->f.size - len;
    unsigned char first;

    if (len == 0)
        return -1;
    if (up['a'] == 0)
        for (i = 0; i < 256; i++)
            up[i] = (unsigned char) toupper (i);
    first = up[(unsigned char) s[0]];
    while (p <= last)
    {
        int avail, full, k;
        const unsigned char *b = vf_ptr (&v->f, p, &avail);

        if (b == NULL)
        {
            p = p - p % BLK + BLK;      /* nicht lesbar: nächster Block */
            continue;
        }
        full = avail;
        if ((long long) avail > last - p + 1)
            avail = (int) (last - p + 1);
        for (k = 0; k < avail; k++)
        {
            if (up[b[k]] != first)
                continue;
            if (k + len <= full)
            {
                for (i = 1; i < len && up[b[k + i]] == up[(unsigned char) s[i]]; i++)
                    ;
            }
            else
            {
                /* Treffer reicht über das Blockende: byteweise, danach den Zeiger neu holen */
                for (i = 1; i < len; i++)
                {
                    int c = vf_get (&v->f, p + k + i);

                    if (c < 0 || up[c] != up[(unsigned char) s[i]])
                        break;
                }
                if (i < len)
                {
                    int again;

                    b = vf_ptr (&v->f, p, &again);
                    if (b == NULL)
                        break;
                }
            }
            if (i == len)
                return p + k;
        }
        p += avail;
        if (kbd_hit () && kbd_get () == K_ESC)
            return -2;
    }
    return -1;
}

static void
do_search (viewer *v, int again)
{
    long long from, hit;

    if (!again || v->search[0] == '\0')
    {
        if (!input_box ("Suchen", "Text suchen:", v->search, sizeof (v->search), 0) || v->search[0] == '\0')
            return;
        from = v->found >= 0 ? v->found + 1 : v->top;
        if (!again)
            from = v->top;
    }
    else
        from = v->found >= 0 ? v->found + 1 : v->top;
    msg_status ("Suchen", "Suche... (Esc bricht ab)");
    hit = find_text (v, from, v->search);
    if (hit == -2)
        return;
    if (hit < 0)
    {
        msg_info ("Suchen", "\"%s\" nicht gefunden.", v->search);
        return;
    }
    v->found = hit;
    v->found_len = (int) strlen (v->search);
    {
        long long ls = line_start (v, hit);

        v->top = ls;
        if (v->wrap)
        {
            /* Teilstück der Zeile, in dem der Treffer beginnt */
            for (;;)
            {
                long long nx = next_line (v, v->top);

                if (nx > hit || nx <= v->top)
                    break;
                v->top = nx;
            }
        }
        else if (hit - ls > scr_cols - 10)
            v->left = (int) (hit - ls) - 10;
        else
            v->left = 0;
    }
    if (v->top > 0)
        line_up (v, 2);
}

static void
do_goto (viewer *v)
{
    char buf[32] = "";
    long long pos;

    if (!input_box ("Gehe zu", "Position (Byte, 0x... für hex, oder nn%):", buf, sizeof (buf), 0)
        || buf[0] == '\0')
        return;
    if (buf[strlen (buf) - 1] == '%')
    {
        long pct = strtol (buf, NULL, 10);

        if (pct < 0)
            pct = 0;
        if (pct > 100)
            pct = 100;
        /* geteilt rechnen: size * pct liefe bei sehr großen Dateien über */
        pos = v->f.size / 100 * pct + v->f.size % 100 * pct / 100;
    }
    else
        pos = strtoll (buf, NULL, 0);
    if (pos < 0)
        pos = 0;
    if (pos > v->f.size)
        pos = v->f.size;
    v->top = line_start (v, pos);
}

int
is_program_file (const char *name)
{
    static const char *ext[] = { ".exe", ".com", ".dll", ".sys", ".ovl", ".drv", ".bin", NULL };
    const char *d = strrchr (name, '.');
    int i;

    if (d == NULL)
        return 0;
    for (i = 0; ext[i] != NULL; i++)
        if (str_icmp (d, ext[i]) == 0)
            return 1;
    return 0;
}

/* F4 im Betrachter: HexView an der aktuellen Stelle, danach zurück */
static int
to_hexview (viewer *v)
{
    long long pos = v->found >= 0 && v->found >= v->top ? v->found : v->top;
    int f10 = 0;

    /* eigene Leseverbindung schließen: HexView darf die Datei beim
     * Speichern umbenennen (Windows verweigert das bei offenen Dateien) */
    vf_close (&v->f);
    pos = hiew_view (v->path, 0, pos, 1, &f10);
    if (vf_open (&v->f, v->path) != 0)
    {
        msg_error ("View", "%s\n%s", v->path, vfs_error ());
        return 1;
    }
    if (pos < 0 || pos > v->f.size)
        pos = 0;
    v->top = line_start (v, pos);
    v->found = -1;
    return f10;
}

void
view_file (const char *path, int hexview)
{
    viewer *v = calloc (1, sizeof (viewer));
    unsigned short *save;
    int key, quit = 0;

    if (v == NULL)
        return;
    if (hexview)
    {
        free (v);
        hiew_view (path, 0, 0, 1, NULL);
        return;
    }
    if (vf_open (&v->f, path) != 0)
    {
        msg_error ("View", "%s\n%s", path, vfs_error ());
        free (v);
        return;
    }
    snprintf (v->path, sizeof (v->path), "%s", path);
    v->wrap = 1;
    v->found = -1;
    scr_save (&save);
    while (!quit)
    {
        v->rows = scr_rows - 2;
        if (v->rows > ROWS_MAX)
            v->rows = ROWS_MAX;
        v->cols = scr_cols;
        draw (v);
        scr_flush ();
        key = kbd_get ();
        switch (key)
        {
        case K_ESC: case K_F (10): case K_F (3): quit = 1; break;
        case K_DOWN: line_down (v, 1); break;
        case K_UP: line_up (v, 1); break;
        case K_PGDN: case ' ': line_down (v, v->rows - 1); break;
        case K_PGUP: line_up (v, v->rows - 1); break;
        case K_HOME: case K_CHOME: v->top = 0; v->left = 0; break;
        case K_END: case K_CEND: go_end (v); break;
        case K_RIGHT: if (!v->wrap && v->left < LINE_MAX_BYTES) v->left += 8; break;
        case K_LEFT: if (!v->wrap) v->left = v->left > 8 ? v->left - 8 : 0; break;
        case K_F (2):
            v->wrap = !v->wrap;
            v->left = 0;
            /* Anfang der Textzeile suchen */
            v->top = line_start (v, v->top);
            break;
        case K_F (4):
            if (to_hexview (v))
                quit = 1;      /* F10 in der HexView beendet beides */
            break;
        case K_F (5): do_goto (v); break;
        case K_F (7): do_search (v, 0); break;
        case K_SF (7): do_search (v, 1); break;
        case K_F (1):
            msg_info ("View", "Pfeile/Bild: blättern, Pos1/Ende: Anfang/Ende\n"
                      "F2 Umbruch, F5 Position, F7 Suchen, Shift-F7 weitersuchen\n"
                      "F4 HexView: Hex, Disassembler, Kopfdaten, Bearbeiten\n"
                      "     (zurück mit Esc)\n"
                      "Esc/F3/F10 Ende");
            break;
        }
    }
    scr_restore (save);
    vf_close (&v->f);
    free (v);
}
