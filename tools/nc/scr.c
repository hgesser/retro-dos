/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Bildschirm: Alles wird in einen Puffer im Speicher gezeichnet und mit
 * scr_flush() auf einmal in den Videospeicher kopiert (kein Flackern).
 * Rahmen mit den Linienzeichen der Codepage 437/850.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"
#include "retrodos.h"

int scr_rows = 25, scr_cols = 80;
int scr_video;                       /* 0 = Textmodus, sonst Grafik (gfx.c) */

static unsigned short *buf;          /* Zeichen | Attribut << 8 */
static unsigned char *icons;         /* je Zelle 0 oder ein Symbol (scr_icon), nur im Grafikmodus gemalt */
static int resume_video;             /* Grafikmodus, der für ein DOS-Programm verlassen wurde */
static unsigned short *user_screen;  /* DOS-Bildschirm für Strg-O, user_rows x user_cols */
static int user_rows, user_cols, user_row, user_col;
static int start_rows;               /* Zeilenzahl beim Start; die stellt scr_done wieder her */
static int started;                  /* zwischen scr_init und scr_done */
static int cur_r = -1, cur_c;

/* Ohne Bildschirmpuffer geht nichts mehr: DOS-Bildschirm zurück und Ende.
 * (exit ruft scr_done über atexit noch einmal; das zweite Mal tut nichts.) */
static void
no_memory (void)
{
    scr_done ();
    fputs (tr ("Zu wenig Speicher\n"), stderr);
    exit (3);
}

static void
alloc_buffers (void)
{
    free (buf);
    free (icons);
    buf = calloc ((size_t) scr_rows * scr_cols, sizeof (unsigned short));
    icons = calloc ((size_t) scr_rows * scr_cols, 1);
    if (buf == NULL || icons == NULL)
        no_memory ();
}

/* Die Panels brauchen 80 Spalten. Nach MODE 40 oder einem Programm, das einen
 * 40-Spalten- oder Grafikmodus hinterlässt, den Textmodus 80x25 einschalten. */
static void
need_80_columns (void)
{
    /* Retro-DOS: immer 80 x 30 */
}

void
scr_init (void)
{
    start_rows = ScreenRows ();
    need_80_columns ();
    scr_rows = ScreenRows ();
    scr_cols = ScreenCols ();
    started = 1;
    scr_grab_user_screen ();
    alloc_buffers ();
    mouse_init ();
}

/* Darf mehrfach und auch ohne scr_init gerufen werden (atexit, Fehlerende) */
void
scr_done (void)
{
    if (!started)
        return;
    started = 0;
    mouse_done ();
    if (scr_video)
    {
        gfx_leave ();
        scr_video = 0;
    }
    if (ScreenRows () != start_rows)
        _set_screen_lines (start_rows);
    if (user_screen != NULL && user_rows == ScreenRows () && user_cols == ScreenCols ())
    {
        ScreenUpdate (user_screen);
        ScreenSetCursor (user_row, user_col);
    }
    else
    {
        ScreenClear ();
        ScreenSetCursor (0, 0);
    }
    _setcursortype (_NORMALCURSOR);
    screen_leave ();
}

void
scr_set_mode (int lines, int video)
{
    int rows, cols;

    if (scr_video)
    {
        gfx_leave ();
        scr_video = 0;
    }
    resume_video = 0;
    if (video != 0 && gfx_enter (video, &rows, &cols))
    {
        scr_video = video;
        scr_rows = rows;
        scr_cols = cols;
    }
    else
    {
        _set_screen_lines (lines);
        need_80_columns ();
        scr_rows = ScreenRows ();
        scr_cols = ScreenCols ();
    }
    alloc_buffers ();
    mouse_init ();              /* der Bereich der Maus hängt an der Bildschirmgröße */
}

void
scr_set_lines (int lines)
{
    scr_set_mode (lines, 0);
}

/* Nach einem DOS-Programm: dessen Bildschirm merken und, wenn nötig, NCNs
 * Bildschirmmodus wieder einschalten. 1 = die Größe wurde neu eingestellt. */
int
scr_after_program (int lines)
{
    scr_grab_user_screen ();
    if (resume_video != 0 || ScreenRows () != scr_rows || ScreenCols () != scr_cols)
    {
        scr_set_mode (lines, resume_video);
        return 1;
    }
    return 0;
}

int
scr_icon_width (void)
{
    return scr_video && cfg.icons ? 2 : 0;
}

/* Zeichen über einer einzelnen Zelle, z. B. der Rollbalken auf dem Rahmen */
void
scr_mark (int r, int c, int id)
{
    if (!scr_video || r < 0 || r >= scr_rows || c < 0 || c >= scr_cols)
        return;
    icons[r * scr_cols + c] = (unsigned char) (1 + id * 2);
}

void
scr_icon (int r, int c, int id)
{
    if (scr_icon_width () == 0 || r < 0 || r >= scr_rows || c < 0 || c + 1 >= scr_cols)
        return;
    icons[r * scr_cols + c] = (unsigned char) (1 + id * 2);
    icons[r * scr_cols + c + 1] = (unsigned char) (2 + id * 2);
}

void
scr_put (int r, int c, int attr, int ch)
{
    if (r < 0 || r >= scr_rows || c < 0 || c >= scr_cols)
        return;
    buf[r * scr_cols + c] = (unsigned short) ((unsigned char) ch | (attr << 8));
    icons[r * scr_cols + c] = 0;
}

void
scr_puts (int r, int c, int attr, const char *s)
{
    while (*s != '\0' && c < scr_cols)
        scr_put (r, c++, attr, (unsigned char) *s++);
}

void
scr_putsn (int r, int c, int attr, const char *s, int width)
{
    int i;

    for (i = 0; i < width; i++)
        scr_put (r, c + i, attr, (*s != '\0') ? (unsigned char) *s++ : ' ');
}

void
scr_fill (int r, int c, int h, int w, int attr, int ch)
{
    int i, j;

    for (i = 0; i < h; i++)
        for (j = 0; j < w; j++)
            scr_put (r + i, c + j, attr, ch);
}

void
scr_box (int r, int c, int h, int w, int attr, int dbl)
{
    int i;
    int hl = dbl ? 0xCD : 0xC4, vl = dbl ? 0xBA : 0xB3;

    scr_put (r, c, attr, dbl ? 0xC9 : 0xDA);
    scr_put (r, c + w - 1, attr, dbl ? 0xBB : 0xBF);
    scr_put (r + h - 1, c, attr, dbl ? 0xC8 : 0xC0);
    scr_put (r + h - 1, c + w - 1, attr, dbl ? 0xBC : 0xD9);
    for (i = 1; i < w - 1; i++)
    {
        scr_put (r, c + i, attr, hl);
        scr_put (r + h - 1, c + i, attr, hl);
    }
    for (i = 1; i < h - 1; i++)
    {
        scr_put (r + i, c, attr, vl);
        scr_put (r + i, c + w - 1, attr, vl);
    }
}

/* Waagrechte Trennlinie in einem Rahmen. tees: an den Enden ╟/╢ (doppelter Rahmen)
 * bzw. ├/┤ (einfacher Rahmen). */
void
scr_hline (int r, int c, int w, int attr, int dbl, int tees)
{
    int i;

    for (i = 0; i < w; i++)
        scr_put (r, c + i, attr, 0xC4);
    if (tees)
    {
        scr_put (r, c, attr, dbl ? 0xC7 : 0xC3);
        scr_put (r, c + w - 1, attr, dbl ? 0xB6 : 0xB4);
    }
}

/* Schattenzelle: Das Zeichen bleibt, die Farbe wird dunkel. Dialoge können
 * größer als der Bildschirm sein, deshalb hier alle vier Ränder prüfen. */
static void
shade (int r, int c)
{
    if (r < 0 || r >= scr_rows || c < 0 || c >= scr_cols)
        return;
    buf[r * scr_cols + c] = (buf[r * scr_cols + c] & 0xFF) | 0x0800;
}

void
scr_shadow (int r, int c, int h, int w)
{
    int i;

    for (i = 1; i <= h; i++)
    {
        shade (r + i, c + w);
        shade (r + i, c + w + 1);
    }
    for (i = 2; i < w + 2; i++)
        shade (r + h, c + i);
}

void
scr_cursor (int r, int c)
{
    cur_r = r;
    cur_c = c;
}

/* Mauszeiger: die Zelle unter der Maus mit umgekehrten Farben. Er steht nur
 * im Bildspeicher, nie im Puffer; scr_flush setzt ihn nach jedem Bildaufbau
 * wieder. Den Zeiger des Maustreibers benutzt NCN nicht. */
static int ptr_r = -1, ptr_c;

static void
ptr_put (int r, int c, int invert)
{
    unsigned short cell;

    if (buf == NULL || r < 0 || r >= scr_rows || c < 0 || c >= scr_cols)
        return;
    cell = buf[r * scr_cols + c];
    ScreenPutChar (cell & 0xFF, ((cell >> 8) & 0xFF) ^ (invert ? 0x77 : 0), c, r);
}

void
scr_pointer (int r, int c)
{
    if (scr_video)
    {
        /* im Grafikmodus ein Pfeil; die genaue Lage setzt scr_pointer_px */
        if (r < 0)
            gfx_pointer (-1, 0);
        ptr_r = -1;
        return;
    }
    if (ptr_r >= 0)
        ptr_put (ptr_r, ptr_c, 0);
    ptr_r = r;
    ptr_c = c;
    if (r >= 0)
        ptr_put (r, c, 1);
}

void
scr_pointer_px (int x, int y)
{
    if (scr_video)
        gfx_pointer (x, y);
}

void
scr_flush (void)
{
    if (scr_video)
    {
        gfx_update (buf, icons, cur_r, cur_c);
        return;
    }
    ScreenUpdate (buf);
    if (ptr_r >= 0)
        ptr_put (ptr_r, ptr_c, 1);
    if (cur_r >= 0)
    {
        ScreenSetCursor (cur_r, cur_c);
        _setcursortype (_NORMALCURSOR);
    }
    else
        _setcursortype (_NOCURSOR);
}

/* Die Sicherung trägt ihre Maße in den ersten beiden Zellen: Ändert sich die
 * Bildschirmgröße zwischen Sichern und Zurückholen, wird nichts kopiert. */
void
scr_save (unsigned short **save)
{
    size_t cells = (size_t) scr_rows * scr_cols, n = cells * sizeof (unsigned short);

    /* Maße, Zellen, dahinter die Symbole */
    *save = malloc (n + 2 * sizeof (unsigned short) + cells);
    if (*save != NULL)
    {
        (*save)[0] = (unsigned short) scr_rows;
        (*save)[1] = (unsigned short) scr_cols;
        memcpy (*save + 2, buf, n);
        memcpy ((unsigned char *) (*save + 2) + n, icons, cells);
    }
}

void
scr_restore (unsigned short *save)
{
    if (save == NULL)
        return;
    if (save[0] == scr_rows && save[1] == scr_cols)
    {
        size_t cells = (size_t) scr_rows * scr_cols, n = cells * sizeof (unsigned short);

        memcpy (buf, save + 2, n);
        memcpy (icons, (unsigned char *) (save + 2) + n, cells);
    }
    free (save);
}

/* DOS-Bildschirm anzeigen, wie er vor dem Start bzw. nach dem letzten
 * Programmaufruf aussah (Strg-O / Panels aus). */
void
scr_show_user_screen (void)
{
    if (scr_video)
    {
        /* DOS-Programme laufen im Textmodus; scr_after_program schaltet zurück */
        resume_video = scr_video;
        gfx_leave ();
        scr_video = 0;
        if (user_rows != ScreenRows () && (user_rows == 43 || user_rows == 50))
            _set_screen_lines (user_rows);
    }
    if (user_screen != NULL && user_rows == ScreenRows () && user_cols == ScreenCols ())
    {
        ScreenUpdate (user_screen);
        ScreenSetCursor (user_row, user_col);
    }
    else
    {
        ScreenClear ();
        ScreenSetCursor (0, 0);
    }
    _setcursortype (_NORMALCURSOR);
    screen_leave ();
}

/* DOS-Bildschirm in den Puffer übernehmen (Panels aus, Befehlszeile bleibt) */
void
scr_draw_user_screen (void)
{
    int i, r, c;

    /* Ist NCNs Bildschirm größer (Grafikmodus), steht der DOS-Bildschirm oben links */
    for (i = 0; i < scr_rows * scr_cols; i++)
        buf[i] = 0x0720;
    memset (icons, 0, (size_t) scr_rows * scr_cols);
    if (user_screen != NULL)
        for (r = 0; r < user_rows && r < scr_rows; r++)
            for (c = 0; c < user_cols && c < scr_cols; c++)
                buf[r * scr_cols + c] = user_screen[r * user_cols + c];
}

/* DOS-Bildschirm merken. Der Puffer richtet sich nach der Größe, die der
 * Bildschirm gerade hat (ein Programm kann z. B. 132x60 hinterlassen). */
void
scr_grab_user_screen (void)
{
    int rows = ScreenRows (), cols = ScreenCols ();
    unsigned short *s = realloc (user_screen, (size_t) rows * cols * sizeof (unsigned short));

    if (s == NULL)
    {
        /* realloc lässt den alten Puffer stehen; seine Maße gelten weiter */
        no_memory ();
        return;
    }
    user_screen = s;
    user_rows = rows;
    user_cols = cols;
    ScreenRetrieve (user_screen);
    ScreenGetCursor (&user_row, &user_col);
}
