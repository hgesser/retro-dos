/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Dialoge (Meldungen, Eingabe, Formulare, Fortschritt) und die Menüleiste
 * mit der Struktur des Norton Commanders 5.5 plus Netzwerkfunktionen.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#include "ncn.h"

/* Rückfrage an main.c: Ist ein Menüpunkt gerade angehakt? */
int ncn_menu_checked (int cmd);

/* ------------------------------------------------------------- Hilfsfunktionen */

/* Text mit '&' bzw. '~' vor dem Kurzbuchstaben ausgeben; liefert Länge ohne Marker */
static int
draw_hot (int r, int c, int attr, int hot_attr, const char *s, char mark)
{
    int n = 0, hot = 0;

    for (; *s; s++)
    {
        if (*s == mark && !hot && s[1] != '\0')
        {
            hot = 1;
            s++;
            scr_put (r, c + n++, hot_attr, (unsigned char) *s);
            continue;
        }
        scr_put (r, c + n++, attr, (unsigned char) *s);
    }
    return n;
}

static int
hot_len (const char *s, char mark)
{
    int n = 0;

    for (; *s; s++)
        if (*s != mark)
            n++;
    return n;
}

static int
hot_char (const char *s, char mark)
{
    const char *p = strchr (s, mark);

    return (p != NULL && p[1] != '\0') ? tolower ((unsigned char) p[1]) : 0;
}

/* Text auf höchstens width Zeichen bringen. Zu langer Text wird in der Mitte
 * gekürzt ("C:\LANG...\DATEI.TXT"): Bei Pfaden und Dateinamen müssen Anfang
 * und Ende lesbar bleiben, sonst sieht man nicht, was z. B. gelöscht wird. */
static void
fit_middle (char *out, size_t size, const char *s, int width)
{
    int len = (int) strlen (s), head, tail;

    if (width > (int) size - 1)
        width = (int) size - 1;
    if (width < 0)
        width = 0;
    if (len <= width)
    {
        memcpy (out, s, (size_t) len + 1);
        return;
    }
    if (width < 5)
    {
        memcpy (out, s, (size_t) width);
        out[width] = '\0';
        return;
    }
    tail = (width - 3) / 2;
    head = width - 3 - tail;
    memcpy (out, s, (size_t) head);
    memcpy (out + head, "...", 3);
    memcpy (out + head + 3, s + len - tail, (size_t) tail + 1);
}

static void
dlg_frame (int r, int c, int h, int w, const char *title, int attr)
{
    scr_fill (r, c, h, w, attr, ' ');
    scr_box (r + 1, c + 2, h - 2, w - 4, attr, 1);
    scr_shadow (r, c, h, w);
    if (title != NULL && *title)
    {
        char t[160];
        int len, tc;

        fit_middle (t, sizeof (t), title, w - 8);
        len = (int) strlen (t) + 2;
        tc = c + (w - len) / 2;
        scr_put (r + 1, tc, attr, ' ');
        scr_puts (r + 1, tc + 1, attr, t);
        scr_put (r + 1, tc + len - 1, attr, ' ');
    }
}

/* ------------------------------------------------------------- Zeileneditor */

typedef struct
{
    char *buf;
    int size, pos, scroll, password, first;
} line_ed;

/* focus: Nur das Feld mit dem Fokus setzt den Bildschirmcursor. Sonst stünde
 * er im zuletzt gezeichneten Eingabefeld, auch wenn ein Kästchen oder Knopf
 * den Fokus hat. */
static void
line_draw (line_ed *e, int r, int c, int w, int attr, int focus)
{
    int len = (int) strlen (e->buf), i;

    if (e->pos < e->scroll)
        e->scroll = e->pos;
    if (e->pos >= e->scroll + w)
        e->scroll = e->pos - w + 1;
    for (i = 0; i < w; i++)
    {
        int k = e->scroll + i;
        int ch = (k < len) ? (e->password ? '*' : (unsigned char) e->buf[k]) : ' ';

        scr_put (r, c + i, attr, ch);
    }
    if (focus)
        scr_cursor (r, c + e->pos - e->scroll);
}

/* 1 = Taste verarbeitet */
static int
line_key (line_ed *e, int key)
{
    int len = (int) strlen (e->buf);

    switch (key)
    {
    case K_LEFT: if (e->pos > 0) e->pos--; break;
    case K_RIGHT: if (e->pos < len) e->pos++; break;
    case K_HOME: e->pos = 0; break;
    case K_END: e->pos = len; break;
    case K_BS:
        if (e->pos > 0)
        {
            memmove (e->buf + e->pos - 1, e->buf + e->pos, (size_t) (len - e->pos + 1));
            e->pos--;
        }
        break;
    case K_DEL:
        if (e->pos < len)
            memmove (e->buf + e->pos, e->buf + e->pos + 1, (size_t) (len - e->pos));
        break;
    case K_CTRL ('y'):
        e->buf[0] = '\0';
        e->pos = 0;
        break;
    default:
        if (key >= 32 && key < 256 && key != 127)
        {
            if (e->first)
            {
                /* Erste Eingabe ersetzt den vorgegebenen Text (wie im NC) */
                e->buf[0] = '\0';
                len = 0;
                e->pos = 0;
            }
            if (len + 1 < e->size)
            {
                memmove (e->buf + e->pos + 1, e->buf + e->pos, (size_t) (len - e->pos + 1));
                e->buf[e->pos++] = (char) key;
            }
        }
        else
            return 0;
    }
    e->first = 0;
    return 1;
}

/* ------------------------------------------------------------- Meldungen */

static int
msg_box_de (const char *title, const char *text, const char *buttons, int error)
{
    const char *lines[24], *b[8];
    char tbuf[1024], bbuf[128];
    int nl = 0, nb = 0, w = 0, i, sel = 0, h, r, c, bw = 0, maxl = scr_rows - 6;
    int attr = error ? C_ERR : C_DLG;
    unsigned short *save;
    char *p;

    /* Zeilen trennen; leere Zeilen bleiben als Abstand erhalten. Der Dialog
     * darf nicht höher als der Bildschirm werden (ein Dateiname von einem
     * Server kann viele Zeilenwechsel enthalten): Der Rest entfällt, "..."
     * zeigt das an. */
    if (maxl > 24)
        maxl = 24;
    if (maxl < 1)
        maxl = 1;
    snprintf (tbuf, sizeof (tbuf), "%s", text);
    for (p = tbuf; p != NULL && nl < maxl;)
    {
        char *e = strchr (p, '\n');

        if (e != NULL)
            *e = '\0';
        lines[nl++] = p;
        p = e != NULL ? e + 1 : NULL;
    }
    if (p != NULL && *p != '\0')
        lines[nl - 1] = "...";
    while (nl > 0 && lines[nl - 1][0] == '\0')
        nl--;
    snprintf (bbuf, sizeof (bbuf), "%s", buttons != NULL ? buttons : "&OK");
    for (p = strtok (bbuf, "|"); p != NULL && nb < 8; p = strtok (NULL, "|"))
    {
        b[nb++] = p;
        bw += hot_len (p, '&') + 6;
    }
    if (nb == 0)
    {
        b[nb++] = "&OK";
        bw = 8;
    }
    for (i = 0; i < nl; i++)
        if ((int) strlen (lines[i]) > w)
            w = (int) strlen (lines[i]);
    if (bw > w)
        w = bw;
    if ((int) strlen (title) + 4 > w)
        w = (int) strlen (title) + 4;
    w += 8;
    if (w > scr_cols - 2)
        w = scr_cols - 2;
    h = nl + 6;
    r = (scr_rows - h) / 2;
    c = (scr_cols - w) / 2;

    scr_save (&save);
    for (;;)
    {
        int bc = c + (w - bw) / 2, key;

        dlg_frame (r, c, h, w, title, attr);
        for (i = 0; i < nl; i++)
        {
            char shown[160];

            /* nichts außerhalb des Rahmens: zu breite Zeilen in der Mitte kürzen */
            fit_middle (shown, sizeof (shown), lines[i], w - 8);
            scr_puts (r + 2 + i, c + (w - (int) strlen (shown)) / 2, attr, shown);
        }
        scr_hline (r + 2 + nl, c + 2, w - 4, attr, 0, 1);
        scr_put (r + 2 + nl, c + 2, attr, 0xC7);
        scr_put (r + 2 + nl, c + w - 3, attr, 0xB6);
        for (i = 0; i < nb; i++)
        {
            int a = (i == sel) ? (error ? C_ERR_BTNSEL : C_DLG_BTNSEL) : attr;
            int bl = hot_len (b[i], '&');

            scr_puts (r + 3 + nl, bc, a, "[ ");
            draw_hot (r + 3 + nl, bc + 2, a, error ? a : (i == sel ? a : C_DLG_HOT), b[i], '&');
            scr_puts (r + 3 + nl, bc + 2 + bl, a, " ]");
            bc += bl + 6;
        }
        scr_cursor (-1, 0);
        scr_flush ();
        key = kbd_get ();
        if (key == K_MOUSE)
        {
            /* Klick auf einen Knopf */
            int x = c + (w - bw) / 2;

            if (mouse.button != 1 || mouse.event == ME_DRAG)
                continue;
            for (i = 0; i < nb; i++)
            {
                int bl = hot_len (b[i], '&');

                if (mouse.row == r + 3 + nl && mouse.col >= x && mouse.col < x + bl + 4)
                    break;
                x += bl + 6;
            }
            if (i < nb)
            {
                sel = i;
                break;
            }
            continue;
        }
        if (key == K_ESC || key == K_F (10))
        {
            sel = -1;
            break;
        }
        if (key == K_ENTER)
            break;
        if (key == K_LEFT || key == K_STAB)
            sel = (sel + nb - 1) % nb;
        else if (key == K_RIGHT || key == K_TAB)
            sel = (sel + 1) % nb;
        else if (key < 256 || (key & 0x0400))
        {
            int ch = tolower (key & 0xFF);

            for (i = 0; i < nb; i++)
                if (hot_char (b[i], '&') == ch)
                    break;
            if (i < nb)
            {
                sel = i;
                break;
            }
        }
    }
    scr_restore (save);
    return sel;
}

void
msg_info (const char *title, const char *fmt, ...)
{
    char text[1024];
    va_list ap;

    va_start (ap, fmt);
    vsnprintf (text, sizeof (text), tr (fmt), ap);
    va_end (ap);
    msg_box (title, text, "&OK", 0);
}

void
msg_error (const char *title, const char *fmt, ...)
{
    char text[1024];
    va_list ap;

    va_start (ap, fmt);
    vsnprintf (text, sizeof (text), tr (fmt), ap);
    va_end (ap);
    msg_box (title, text, "&OK", 1);
}

/* Hinweis ohne Tastendruck (z. B. "Verbinde..."), auch mehrzeilig (\n,
 * höchstens 8 Zeilen). Der Hintergrund wird nicht verändert; der Hinweis
 * verschwindet beim nächsten scr_flush(). */
static void
msg_status_de (const char *title, const char *text)
{
    unsigned short *save;
    const char *p = text;
    int w = 30, h, r, c, lines = 0, i;

    while (lines < 8)
    {
        int len = (int) strcspn (p, "\n");

        if (len + 10 > w)
            w = len + 10;
        lines++;
        p += len;
        if (*p == '\0')
            break;
        p++;
    }
    if (w > scr_cols - 2)
        w = scr_cols - 2;
    h = lines + 4;
    r = (scr_rows - h) / 2;
    c = (scr_cols - w) / 2;
    scr_save (&save);
    dlg_frame (r, c, h, w, title, C_DLG);
    for (p = text, i = 0; i < lines; i++)
    {
        char line[200];
        int len = (int) strcspn (p, "\n");

        snprintf (line, sizeof (line), "%.*s", len, p);
        scr_putsn (r + 2 + i, c + 5, C_DLG, line, w - 10);
        p += len;
        if (*p == '\n')
            p++;
    }
    scr_cursor (-1, 0);
    scr_flush ();
    scr_restore (save);
}

int
input_box (const char *title, const char *prompt, char *buf, int size, int password)
{
    form_field f[] = {
        { F_TEXT, 0, 0, tr (prompt), NULL, 0, NULL, 0, 0 }, /* kann einen Dateinamen enthalten */
        { password ? F_PASSWORD : F_INPUT, 1, 0, NULL, buf, size, NULL, 0, 0 },
        { F_BUTTON, 3, 0, "&OK", NULL, 0, NULL, 0, 0 },
        { F_BUTTON, 3, 0, "&Abbruch", NULL, 0, NULL, 0, 0 },
    };
    int w = (int) strlen (prompt) + 8;

    if (w < 60)
        w = 60;
    if (w > scr_cols - 4)
        w = scr_cols - 4;
    f[1].width = w - 8;
    f[2].col = w / 2 - 14;
    f[3].col = w / 2 - 2;
    return form_run (title, 8, w, f, 4, 0) == 2;
}

/* ------------------------------------------------------------- Formulare */

static int
focusable (const form_field *f)
{
    return f->type != F_LABEL && f->type != F_TEXT;
}

int
form_run (const char *title, int h, int w, form_field *f, int n, int error)
{
    return form_run_focus (title, h, w, f, n, error, -1);
}

static int
form_run_focus_de (const char *title, int h, int w, form_field *f, int n, int error, int focus)
{
    int r = (scr_rows - h) / 2, c = (scr_cols - w) / 2;
    int foc, i, ret = -1, first_button = -1;
    int attr = error ? C_ERR : C_DLG;
    line_ed *ed = calloc ((size_t) n, sizeof (line_ed));
    unsigned short *save;

    if (ed == NULL)
        return -1;          /* kein Speicher: wie Esc, das ändert nichts */
    for (i = 0; i < n; i++)
    {
        if (f[i].type == F_INPUT || f[i].type == F_PASSWORD)
        {
            ed[i].buf = f[i].buf;
            ed[i].size = f[i].size;
            ed[i].pos = (int) strlen (f[i].buf);
            ed[i].password = f[i].type == F_PASSWORD;
            ed[i].first = 1;
            if (f[i].width == 0)
                f[i].width = w - 8 - f[i].col;
        }
        if (f[i].type == F_BUTTON && first_button < 0)
            first_button = i;
    }
    for (foc = 0; foc < n && !focusable (&f[foc]); foc++)
        ;
    if (focus >= 0 && focus < n && focusable (&f[focus]))
        foc = focus;

    scr_save (&save);
    for (;;)
    {
        int key, ir = r + 2, ic = c + 4;

        dlg_frame (r, c, h, w, title, attr);
        scr_cursor (-1, 0);
        for (i = 0; i < n; i++)
        {
            int fr = ir + f[i].row, fc = ic + f[i].col, a = attr;

            switch (f[i].type)
            {
            case F_LABEL:
                if (f[i].text != NULL)
                    draw_hot (fr, fc, attr, C_DLG_HOT, f[i].text, '&');
                break;
            case F_TEXT:
                /* Text mit fremdem Inhalt (Dateiname): '&' ist hier ein Zeichen */
                if (f[i].text != NULL)
                {
                    char shown[160];

                    fit_middle (shown, sizeof (shown), f[i].text, w - 8 - f[i].col);
                    scr_puts (fr, fc, attr, shown);
                }
                break;
            case F_INPUT:
            case F_PASSWORD:
                if (f[i].text != NULL)
                {
                    int l = draw_hot (fr, fc, attr, C_DLG_HOT, f[i].text, '&');
                    fc += l + 1;
                }
                if (i == foc)
                    line_draw (&ed[i], fr, fc, f[i].width, C_DLG_INPUT, 1);
                else
                {
                    /* ohne Fokus: Anfang des Textes zeigen */
                    line_ed tmp = ed[i];

                    tmp.pos = 0;
                    tmp.scroll = 0;
                    line_draw (&tmp, fr, fc, f[i].width, C_DLG_INPUT, 0);
                }
                break;
            case F_CHECK:
                /* die Klammern zeigen den Fokus (der Cursor allein ist leicht zu übersehen) */
                a = (i == foc) ? (error ? C_ERR_BTNSEL : C_DLG_BTNSEL) : attr;
                scr_puts (fr, fc, a, *f[i].value ? "[x]" : "[ ]");
                draw_hot (fr, fc + 4, attr, C_DLG_HOT, f[i].text, '&');
                if (i == foc)
                    scr_cursor (fr, fc + 1);
                break;
            case F_RADIO:
                a = (i == foc) ? (error ? C_ERR_BTNSEL : C_DLG_BTNSEL) : attr;
                scr_puts (fr, fc, a, *f[i].value == f[i].radio_value ? "(\x07)" : "( )");
                draw_hot (fr, fc + 4, attr, C_DLG_HOT, f[i].text, '&');
                if (i == foc)
                    scr_cursor (fr, fc + 1);
                break;
            case F_BUTTON:
                {
                    int l = hot_len (f[i].text, '&');

                    a = (i == foc) ? (error ? C_ERR_BTNSEL : C_DLG_BTNSEL) : attr;
                    scr_puts (fr, fc, a, "[ ");
                    draw_hot (fr, fc + 2, a, (i == foc) ? a : C_DLG_HOT, f[i].text, '&');
                    scr_puts (fr, fc + 2 + l, a, " ]");
                }
                break;
            }
        }
        scr_flush ();

        key = kbd_get ();
        if (key == K_MOUSE)
        {
            /* Klick: Feld wählen, Kästchen umschalten, Knopf drücken */
            int hit = -1;

            if (mouse.button != 1 || mouse.event == ME_DRAG)
                continue;
            for (i = 0; i < n && hit < 0; i++)
            {
                int fr = ir + f[i].row, fc = ic + f[i].col, fw = 0;

                if (f[i].type == F_INPUT || f[i].type == F_PASSWORD)
                {
                    if (f[i].text != NULL)
                        fc += hot_len (f[i].text, '&') + 1;
                    fw = f[i].width;
                }
                else if (f[i].type == F_CHECK || f[i].type == F_RADIO || f[i].type == F_BUTTON)
                    fw = 4 + hot_len (f[i].text, '&');
                if (fw > 0 && mouse.row == fr && mouse.col >= fc && mouse.col < fc + fw)
                    hit = i;
            }
            if (hit < 0)
                continue;
            foc = hit;
            if (f[hit].type == F_CHECK)
                *f[hit].value = !*f[hit].value;
            else if (f[hit].type == F_RADIO)
                *f[hit].value = f[hit].radio_value;
            else if (f[hit].type == F_BUTTON)
            {
                ret = hit;
                break;
            }
            continue;
        }
        if (key == K_ESC || key == K_F (10))
            break;
        if (key == K_TAB || key == K_DOWN)
        {
            do
                foc = (foc + 1) % n;
            while (!focusable (&f[foc]));
            continue;
        }
        if (key == K_STAB || key == K_UP)
        {
            do
                foc = (foc + n - 1) % n;
            while (!focusable (&f[foc]));
            continue;
        }
        if (key == K_ENTER)
        {
            if (f[foc].type == F_BUTTON)
                ret = foc;
            else
                ret = first_button;
            break;
        }
        if (f[foc].type == F_INPUT || f[foc].type == F_PASSWORD)
        {
            if (line_key (&ed[foc], key))
                continue;
        }
        if (key == ' ' && f[foc].type == F_CHECK)
        {
            *f[foc].value = !*f[foc].value;
            continue;
        }
        if (key == ' ' && f[foc].type == F_RADIO)
        {
            *f[foc].value = f[foc].radio_value;
            continue;
        }
        if (key == ' ' && f[foc].type == F_BUTTON)
        {
            ret = foc;
            break;
        }
        /* Kurzbuchstabe: Alt+Taste immer, einfache Taste außerhalb von Eingabefeldern */
        {
            int ch = 0;

            if (key & 0x0400)
                ch = key & 0xFF;
            else if (key < 128 && f[foc].type != F_INPUT && f[foc].type != F_PASSWORD)
                ch = tolower (key);
            if (ch != 0)
                for (i = 0; i < n; i++)
                    if (f[i].type != F_TEXT && f[i].text != NULL && hot_char (f[i].text, '&') == ch)
                    {
                        int t = i;

                        if (f[i].type == F_LABEL && i + 1 < n)
                            t = i + 1;   /* Beschriftung: nächstes Feld */
                        foc = t;
                        if (f[t].type == F_CHECK)
                            *f[t].value = !*f[t].value;
                        else if (f[t].type == F_RADIO)
                            *f[t].value = f[t].radio_value;
                        else if (f[t].type == F_BUTTON)
                        {
                            ret = t;
                            goto done;
                        }
                        break;
                    }
        }
    }
done:
    free (ed);
    scr_restore (save);
    scr_cursor (-1, 0);
    return ret;
}

/* ------------------------------------------------------------- Auswahlliste */

/* Senkrechte Liste; "-" = Trennlinie. Rückgabe: Index oder -1 (Esc).
 * Ein Buchstabe springt zum nächsten Eintrag mit diesem Anfang. */
static int
list_box_de (const char *title, const char *const *items, int n, int sel)
{
    int w = (int) strlen (title) + 6, i, h, r, c, top = 0, vis, ret = -1;
    unsigned short *save;

    for (i = 0; i < n; i++)
        if ((int) strlen (items[i]) + 8 > w)
            w = (int) strlen (items[i]) + 8;
    if (w > scr_cols - 4)
        w = scr_cols - 4;
    vis = n;
    if (vis > scr_rows - 6)
        vis = scr_rows - 6;
    h = vis + 4;
    r = (scr_rows - h) / 2;
    c = (scr_cols - w) / 2;
    if (sel < 0 || sel >= n)
        sel = 0;
    while (sel < n - 1 && items[sel][0] == '-' && items[sel][1] == '\0')
        sel++;
    scr_save (&save);
    for (;;)
    {
        int key;

        if (sel < top)
            top = sel;
        if (sel >= top + vis)
            top = sel - vis + 1;
        dlg_frame (r, c, h, w, title, C_DLG);
        for (i = 0; i < vis && top + i < n; i++)
        {
            const char *it = items[top + i];

            if (it[0] == '-' && it[1] == '\0')
            {
                scr_hline (r + 2 + i, c + 2, w - 4, C_DLG, 1, 1);
                continue;
            }
            scr_fill (r + 2 + i, c + 3, 1, w - 6, top + i == sel ? C_DLG_BTNSEL : C_DLG, ' ');
            scr_putsn (r + 2 + i, c + 4, top + i == sel ? C_DLG_BTNSEL : C_DLG, it, w - 8);
        }
        scr_cursor (-1, 0);
        scr_flush ();
        key = kbd_get ();
        if (key == K_MOUSE)
        {
            /* Klick auf einen Eintrag wählt ihn */
            int idx = top + mouse.row - (r + 2);

            if (mouse.button == 1 && mouse.event != ME_DRAG && mouse.row >= r + 2 && mouse.row < r + 2 + vis
                && mouse.col >= c + 3 && mouse.col < c + w - 3 && idx < n
                && !(items[idx][0] == '-' && items[idx][1] == '\0'))
            {
                ret = idx;
                break;
            }
            continue;
        }
        if (key == K_ESC || key == K_F (10))
            break;
        if (key == K_ENTER)
        {
            ret = sel;
            break;
        }
        if (key == K_UP || key == K_DOWN)
        {
            int d = key == K_DOWN ? 1 : -1, s2 = sel;

            do
                s2 += d;
            while (s2 >= 0 && s2 < n && items[s2][0] == '-' && items[s2][1] == '\0');
            if (s2 >= 0 && s2 < n)
                sel = s2;
            continue;
        }
        if (key == K_HOME)
            sel = 0;
        else if (key == K_END)
            sel = n - 1;
        else if (key == K_PGUP)
            sel = sel > vis ? sel - vis : 0;
        else if (key == K_PGDN)
            sel = sel + vis < n ? sel + vis : n - 1;
        else if (key < 256 && key > ' ')
        {
            int ch = toupper (key);

            for (i = 1; i <= n; i++)
            {
                int k = (sel + i) % n;

                if (toupper ((unsigned char) items[k][0]) == ch)
                {
                    sel = k;
                    break;
                }
            }
        }
        while (sel < n - 1 && items[sel][0] == '-' && items[sel][1] == '\0')
            sel++;
    }
    scr_restore (save);
    return ret;
}

/* ------------------------------------------------------------- Textfenster */

/* Mehrzeiliger Text zum Lesen (Hilfe, Kopfdaten), blättern mit Pfeilen/Bild */
static void
text_box_de (const char *title, const char *text)
{
    char *buf = xstrdup (text), *p;
    const char *lines[400];
    int n = 0, w = (int) strlen (title) + 8, h, r, c, top = 0, vis, i;
    unsigned short *save;

    for (p = buf; p != NULL && n < 400;)
    {
        char *nl = strchr (p, '\n');

        if (nl != NULL)
            *nl = '\0';
        lines[n++] = p;
        p = nl != NULL ? nl + 1 : NULL;
    }
    while (n > 0 && lines[n - 1][0] == '\0')
        n--;
    for (i = 0; i < n; i++)
        if ((int) strlen (lines[i]) + 8 > w)
            w = (int) strlen (lines[i]) + 8;
    if (w > scr_cols - 2)
        w = scr_cols - 2;
    vis = n < scr_rows - 6 ? n : scr_rows - 6;
    h = vis + 4;
    r = (scr_rows - h) / 2;
    c = (scr_cols - w) / 2;
    scr_save (&save);
    for (;;)
    {
        int key;

        dlg_frame (r, c, h, w, title, C_DLG);
        for (i = 0; i < vis; i++)
            scr_putsn (r + 2 + i, c + 4, C_DLG, top + i < n ? lines[top + i] : "", w - 8);
        if (n > vis)
        {
            char pos[24];

            snprintf (pos, sizeof (pos), " %d/%d ", top + vis, n);
            scr_puts (r + h - 2, c + w - 4 - (int) strlen (pos), C_DLG, pos);
        }
        scr_cursor (-1, 0);
        scr_flush ();
        key = kbd_get ();
        if (key == K_ESC || key == K_ENTER || key == K_F (10) || key == ' ')
            break;
        if (key == K_DOWN && top + vis < n)
            top++;
        else if (key == K_UP && top > 0)
            top--;
        else if (key == K_PGDN)
            top = top + vis < n - vis ? top + vis : (n > vis ? n - vis : 0);
        else if (key == K_PGUP)
            top = top > vis ? top - vis : 0;
        else if (key == K_HOME)
            top = 0;
        else if (key == K_END)
            top = n > vis ? n - vis : 0;
    }
    scr_restore (save);
    free (buf);
}

/* ------------------------------------------------------------- Sprache */

/* Die Dialoge oben arbeiten mit dem Text, den sie bekommen. Hier, an ihren
 * Eingängen, wird übersetzt (lang.h): Titel, Knöpfe, feste Texte und
 * Beschriftungen. Zusammengesetzte Texte hat schon snprintf übersetzt; was
 * tr() nicht kennt (Dateinamen, Pfade), bleibt, wie es ist. */
int
msg_box (const char *title, const char *text, const char *buttons, int error)
{
    return msg_box_de (tr (title), tr (text), tr (buttons), error);
}

void
msg_status (const char *title, const char *text)
{
    msg_status_de (tr (title), tr (text));
}

void
text_box (const char *title, const char *text)
{
    text_box_de (tr (title), tr (text));
}

int
list_box (const char *title, const char *const *items, int n, int sel)
{
    const char **t = xmalloc ((size_t) (n > 0 ? n : 1) * sizeof (*t));
    int i, r;

    for (i = 0; i < n; i++)
        t[i] = tr (items[i]);
    r = list_box_de (tr (title), t, n, sel);
    free (t);
    return r;
}

int
form_run_focus (const char *title, int h, int w, form_field *f, int n, int error, int focus)
{
    int i;

    /* F_TEXT trägt fremden Inhalt (Dateinamen): nicht übersetzen */
    for (i = 0; i < n; i++)
        if (f[i].type != F_TEXT && f[i].text != NULL)
            f[i].text = tr (f[i].text);
    return form_run_focus_de (tr (title), h, w, f, n, error, focus);
}

/* ------------------------------------------------------------- Fortschritt */

static unsigned short *prog_save;
static int prog_r, prog_c, prog_w = 64, prog_h = 9;
static char prog_title[64];

void
progress_open (const char *title)
{
    snprintf (prog_title, sizeof (prog_title), "%s", tr (title));
    prog_r = (scr_rows - prog_h) / 2;
    prog_c = (scr_cols - prog_w) / 2;
    scr_save (&prog_save);
}

int
progress_update (const char *line1, const char *line2, long long done, long long total)
{
    int i, bar = prog_w - 12, fill = 0;
    char pct[16];

    dlg_frame (prog_r, prog_c, prog_h, prog_w, prog_title, C_DLG);
    scr_putsn (prog_r + 2, prog_c + 4, C_DLG, line1 != NULL ? tr (line1) : "", prog_w - 8);
    scr_putsn (prog_r + 3, prog_c + 4, C_DLG, line2 != NULL ? line2 : "", prog_w - 8);
    if (total > 0)
        fill = (int) ((done * bar) / total);
    for (i = 0; i < bar; i++)
        scr_put (prog_r + 5, prog_c + 4 + i, C_DLG, i < fill ? 0xDB : 0xB0);
    snprintf (pct, sizeof (pct), "%3d%%", total > 0 ? (int) ((done * 100) / total) : 0);
    scr_puts (prog_r + 5, prog_c + 5 + bar, C_DLG, pct);
    scr_puts (prog_r + 6, prog_c + 4, C_DLG, tr ("Esc = Abbruch"));
    scr_cursor (-1, 0);
    scr_flush ();
    while (kbd_hit ())
        if (kbd_get () == K_ESC)
            return msg_box (prog_title, "Vorgang abbrechen?", "&Ja|&Nein", 0) == 0;
    return 0;
}

void
progress_close (void)
{
    scr_restore (prog_save);
    prog_save = NULL;
}

/* ------------------------------------------------------------- Menüleiste */

typedef struct
{
    const char *text;   /* ~ vor dem Kurzbuchstaben; "-" = Trennlinie */
    const char *key;
    int cmd;
} mitem;

static const mitem m_panel[] = {
    { "~Kurz", "", CMD_BRIEF },
    { "~Lang", "", CMD_FULL },
    { "~Breit", "", CMD_WIDE },
    { "~Info", "", CMD_INFO },
    { "Ba~um", "", CMD_TREE },
    { "~Schnellansicht", "", CMD_QUICKVIEW },
    { "Suc~hergebnis", "", CMD_FINDPANEL },
    { "~Verzeichnisinfo", "", CMD_DIRINFO },
    { "Ein/~Aus", "Strg-F1", CMD_ONOFF },
    { "-", NULL, 0 },
    { "~Name", "Strg-F3", CMD_SORT_NAME },
    { "E~rweiterung", "Strg-F4", CMD_SORT_EXT },
    { "~Zeit", "Strg-F5", CMD_SORT_TIME },
    { "~Größe", "Strg-F6", CMD_SORT_SIZE },
    { "Unsor~tiert", "Strg-F7", CMD_SORT_UNSORTED },
    { "-", NULL, 0 },
    { "Neu ~einlesen", "", CMD_REREAD },
    { "~Filter...", "", CMD_FILTER },
    { "Lauf~werk...", "Alt-F1", CMD_DRIVE },
    { NULL, NULL, 0 }
};

static const mitem m_files[] = {
    { "~Hilfe", "F1", CMD_HELP },
    { "~Benutzermenü", "F2", CMD_USERMENU },
    { "An~sehen", "F3", CMD_VIEW },
    { "Bea~rbeiten", "F4", CMD_EDIT },
    { "~Kopieren", "F5", CMD_COPY },
    { "~Umbenennen/Bewegen", "F6", CMD_MOVE },
    { "~Verzeichnis erstellen", "F7", CMD_MKDIR },
    { "~Löschen", "F8", CMD_DELETE },
    { "-", NULL, 0 },
    { "Datei~attribute", "", CMD_ATTRIB },
    { "-", NULL, 0 },
    { "~Gruppe markieren", "+", CMD_SELECT },
    { "Gruppe ab~wählen", "-", CMD_DESELECT },
    { "~Markierung umkehren", "*", CMD_INVERT },
    { "Markierung wie~derherstellen", "", CMD_RESTORE },
    { "-", NULL, 0 },
    { "Bee~nden", "F10", CMD_QUIT },
    { NULL, NULL, 0 }
};

static const mitem m_commands[] = {
    { "~NCD-Baum", "Alt-F10", CMD_NCD },
    { "Datei ~suchen", "Alt-F7", CMD_FIND },
    { "~Verlauf", "Alt-F8", CMD_HISTORY },
    { "System~information", "", CMD_SYSINFO },
    { "-", NULL, 0 },
    { "~Fenster tauschen", "Strg-U", CMD_SWAP },
    { "Fenster ein/~aus", "Strg-O", CMD_PANELS },
    { "Verzeichnisse vergleichen", "", CMD_COMPARE },
    { "-", NULL, 0 },
    { "~Menüdatei bearbeiten...", "", CMD_MENUEDIT },
    { "Er~weiterungsdatei bearbeiten...", "", CMD_EXTEDIT },
    { "E~ditoren...", "", CMD_EDITORS },
    { "-", NULL, 0 },
    { "~Konfiguration...", "", CMD_CONFIG },
    { NULL, NULL, 0 }
};

/* Tools: Einträge aus TOOLS.MNU ("Name;Befehl" je Zeile) */
#define MAX_TOOLS 32
static mitem m_tools[MAX_TOOLS + 1];
static char tool_names[MAX_TOOLS][48];
char tool_cmds[MAX_TOOLS][160];

static void
load_tools (void)
{
    char path[NCN_PATH], line[256];
    FILE *f = NULL;
    int n = 0, rc;

    if (path_join (path, ncn_dir, "TOOLS.MNU") == 0)
        f = fopen (path, "r");
    if (f != NULL)
    {
        while (n < MAX_TOOLS && (rc = read_line (f, line, sizeof (line))) != 0)
        {
            char *semi;

            if (rc < 0)
                continue;       /* überlange Zeile: nicht in Stücken deuten */
            semi = strchr (line, ';');
            if (semi == NULL || line[0] == '\0' || line[0] == ';' || line[0] == '#')
                continue;
            *semi = '\0';
            if (strcmp (line, "-") == 0)
                continue;       /* "-" wäre eine Trennlinie und nicht wählbar */
            snprintf (tool_names[n], sizeof (tool_names[n]), "%.47s", line);
            snprintf (tool_cmds[n], sizeof (tool_cmds[n]), "%s", semi + 1);
            m_tools[n].text = tool_names[n];
            m_tools[n].key = "";
            m_tools[n].cmd = CMD_TOOL_BASE + n;
            n++;
        }
        fclose (f);
    }
    m_tools[n].text = NULL;
}

static const struct
{
    const char *title;
    const mitem *items;
    int right;
} menus[] = {
    { "~Links", m_panel, 0 },
    { "~Dateien", m_files, 0 },
    { "~Befehle", m_commands, 0 },
    { "T~ools", m_tools, 0 },
    { "~Rechts", m_panel, 1 },
};
#define NMENUS 5

static void
draw_bar (int sel, int *pos)
{
    int i, c = 2;

    scr_fill (0, 0, 1, scr_cols, C_MENU, ' ');
    for (i = 0; i < NMENUS; i++)
    {
        int l = hot_len (tr (menus[i].title), '~');
        int a = (i == sel) ? C_MENU_SEL : C_MENU, ha = (i == sel) ? C_MENU_SELHOT : C_MENU_HOT;

        pos[i] = c;
        scr_put (0, c, a, ' ');
        draw_hot (0, c + 1, a, ha, tr (menus[i].title), '~');
        scr_put (0, c + 1 + l, a, ' ');
        c += l + 4;
    }
}

void
menu_draw_idle (void)
{
    int pos[NMENUS];
    time_t now = time (NULL);
    struct tm *t = localtime (&now);
    char clock[8];

    draw_bar (-1, pos);
    if (t != NULL && scr_cols >= 70)
    {
        snprintf (clock, sizeof (clock), "%2d:%02d", t->tm_hour, t->tm_min);
        scr_puts (0, scr_cols - 6, C_MENU, clock);
    }
}

/* Trennlinie ist nur ein Eintrag, der genau "-" heißt (Namen in TOOLS.MNU
 * dürfen mit '-' anfangen) */
static int
is_sep (const mitem *it)
{
    return it->text[0] == '-' && it->text[1] == '\0';
}

static const char *
item_key (const mitem *it, int right)
{
    if (right && it->cmd == CMD_ONOFF)
        return tr ("Strg-F2");
    if (right && it->cmd == CMD_DRIVE)
        return "Alt-F2";
    return it->key != NULL ? tr (it->key) : "";
}

int
menu_at (int col)
{
    int i, c = 2;

    for (i = 0; i < NMENUS; i++)
    {
        int l = hot_len (tr (menus[i].title), '~');

        if (col >= c && col < c + l + 2)
            return i;
        c += l + 4;
    }
    return -1;
}

int
menu_run (int m)
{
    int pos[NMENUS], sel = 0, open = 1, i;
    unsigned short *save;

    load_tools ();
    scr_save (&save);
    for (;;)
    {
        const mitem *it = menus[m].items;
        int n = 0, w = 0, r = 1, c = 0, key, kw = 0, bw = 0;
        unsigned short *save2;

        for (n = 0; it[n].text != NULL; n++)
        {
            int l = hot_len (tr (it[n].text), '~'), kl = (int) strlen (item_key (&it[n], menus[m].right));

            if (l > w)
                w = l;
            if (kl > kw)
                kw = kl;
        }
        scr_restore (save);
        scr_save (&save);
        draw_bar (m, pos);
        if (sel >= n)
            sel = 0;
        while (sel < n && is_sep (&it[sel]))
            sel++;
        if (sel >= n)
            sel = 0;

        scr_save (&save2);
        if (open && n > 0)
        {
            bw = w + kw + 7;
            c = pos[m];
            if (c + bw > scr_cols)
                c = scr_cols - bw;
            scr_fill (r, c, n + 2, bw, C_MENU, ' ');
            scr_box (r, c, n + 2, bw, C_MENU, 1);
            scr_shadow (r, c, n + 2, bw);
            for (i = 0; i < n; i++)
            {
                int a = (i == sel) ? C_MENU_SEL : C_MENU, ha = (i == sel) ? C_MENU_SELHOT : C_MENU_HOT;

                if (is_sep (&it[i]))
                {
                    scr_hline (r + 1 + i, c, bw, C_MENU, 1, 1);
                    continue;
                }
                scr_fill (r + 1 + i, c + 1, 1, bw - 2, a, ' ');
                if (ncn_menu_checked (it[i].cmd | (menus[m].right ? CMD_RIGHT : 0)))
                    scr_put (r + 1 + i, c + 1, a, 0xFB);      /* Haken */
                draw_hot (r + 1 + i, c + 2, a, ha, tr (it[i].text), '~');
                scr_puts (r + 1 + i, c + bw - 2 - (int) strlen (item_key (&it[i], menus[m].right)),
                          a, item_key (&it[i], menus[m].right));
            }
        }
        else if (open)
        {
            /* leeres Tools-Menü */
            c = pos[m];
            scr_fill (r, c, 3, 34, C_MENU, ' ');
            scr_box (r, c, 3, 34, C_MENU, 1);
            scr_puts (r + 1, c + 2, C_MENU, tr ("(keine Einträge in TOOLS.MNU)"));
        }
        scr_cursor (-1, 0);
        scr_flush ();
        scr_restore (save2);

        key = kbd_get ();
        if (key == K_MOUSE)
        {
            if (mouse.button != 1 || mouse.event == ME_DRAG)
                continue;
            if (mouse.row == 0)
            {
                /* anderes Menü */
                i = menu_at (mouse.col);
                if (i >= 0)
                {
                    m = i;
                    sel = 0;
                    open = 1;
                }
                continue;
            }
            if (bw > 0 && mouse.row > r && mouse.row <= r + n && mouse.col > c && mouse.col < c + bw - 1)
            {
                /* Eintrag */
                i = mouse.row - r - 1;
                if (is_sep (&it[i]))
                    continue;
                scr_restore (save);
                return it[i].cmd | (menus[m].right ? CMD_RIGHT : 0);
            }
            break;              /* daneben geklickt: Menü zu */
        }
        if (key == K_ESC || key == K_F (9) || key == K_F (10))
            break;
        if (key == K_LEFT)
        {
            m = (m + NMENUS - 1) % NMENUS;
            sel = 0;
            continue;
        }
        if (key == K_RIGHT)
        {
            m = (m + 1) % NMENUS;
            sel = 0;
            continue;
        }
        if (n == 0)
            continue;
        if (key == K_DOWN || key == K_UP)
        {
            int d = (key == K_DOWN) ? 1 : n - 1, tries = n;

            do
                sel = (sel + d) % n;
            while (is_sep (&it[sel]) && --tries > 0);
            open = 1;
            continue;
        }
        if (key == K_HOME)
        {
            sel = 0;
            continue;
        }
        if (key == K_END)
        {
            sel = n - 1;
            while (sel > 0 && is_sep (&it[sel]))
                sel--;
            continue;
        }
        if (key == K_ENTER)
        {
            if (is_sep (&it[sel]))
                continue;
            scr_restore (save);
            return it[sel].cmd | (menus[m].right ? CMD_RIGHT : 0);
        }
        if (key < 256 || (key & 0x0400))
        {
            int ch = tolower (key & 0xFF);

            /* Alt+Buchstabe bzw. Buchstabe wechselt das Menü, wenn kein Eintrag passt */
            for (i = 0; i < n; i++)
                if (!is_sep (&it[i]) && hot_char (tr (it[i].text), '~') == ch)
                {
                    scr_restore (save);
                    return it[i].cmd | (menus[m].right ? CMD_RIGHT : 0);
                }
            for (i = 0; i < NMENUS; i++)
                if (hot_char (tr (menus[i].title), '~') == ch)
                {
                    m = i;
                    sel = 0;
                    break;
                }
        }
    }
    scr_restore (save);
    return 0;
}
