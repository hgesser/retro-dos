/* Retro-DOS, siehe README.md. SPDX-License-Identifier: MPL-2.0
 *
 * retrodos.c: Bildschirm und Tastatur von Retro-DOS (ersetzt kbd.c und
 * gfx.c), dazu Platzhalter für Maus, Netzwerk und Archive, die es hier
 * nicht gibt. */
#include <keyboard.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "ncn.h"
#include "retrodos.h"

/* ---- Bildschirm ---- */

static int cursor_row, cursor_col, cursor_on = 1;

void
ScreenUpdate (const unsigned short *cells)
{
    memcpy (screen, cells, sizeof (screen));
    screen_cursor (cursor_col, cursor_row, cursor_on);
    screen_update ();
}

/* Was andere Programme auf den Bildschirm geschrieben haben */
void
ScreenRetrieve (unsigned short *cells)
{
    int at = screen_read ((uint16_t (*)[SCREEN_WIDTH]) cells);

    cursor_row = at >> 8;
    cursor_col = at & 0xFF;
}

void
ScreenGetCursor (int *row, int *col)
{
    *row = cursor_row;
    *col = cursor_col;
}

void
ScreenClear (void)
{
    int x, y;

    for (y = 0; y < SCREEN_HEIGHT; y++)
        for (x = 0; x < SCREEN_WIDTH; x++)
            screen[y][x] = 0x0720;
    screen_update ();
}

void
ScreenPutChar (int ch, int attr, int x, int y)
{
    screen[y][x] = (uint16_t) (attr << 8 | (ch & 0xFF));
}

/* scr_flush setzt den Cursor erst nach ScreenUpdate */
void
ScreenSetCursor (int row, int col)
{
    cursor_row = row;
    cursor_col = col;
}

void
_setcursortype (int type)
{
    cursor_on = type;
    screen_cursor (cursor_col, cursor_row, cursor_on);
    screen_update ();
}

/* Im Grafikmodus läuft NCN hier nicht */
int gfx_enter (int video, int *rows, int *cols) { (void) video; (void) rows; (void) cols; return 0; }
void gfx_leave (void) { }
void gfx_update (const unsigned short *b, const unsigned char *i, int r, int c) { (void) b; (void) i; (void) r; (void) c; }
void gfx_pointer (int x, int y) { (void) x; (void) y; }

/* ---- Tastatur ---- */

int kbd_hit (void) { return key_ready (); }

/* Ob gerade eine Umschalttaste gedrückt ist, erfährt ein Programm unter
 * Retro-DOS nicht, nur, welche zu einer Taste gehörte */
int kbd_shift (void) { return 0; }

int
kbd_get (void)
{
    /* Buchstabentasten, Scancodes 10h bis 32h */
    static const char letters[] = "qwertyuiop\0\0\0\0asdfghjkl\0\0\0\0\0zxcvbnm";
    int shift = key_shift ();   /* wartet nicht */
    unsigned key, scan, ch;

    while (!key_ready ())
        ;
    shift = key_shift ();
    key = key_read ();
    scan = key >> 8 & 0xFF;
    ch = key & 0xFF;

    if (ch != 0)
        return (int) ch;
    if (scan >= 0x10 && scan <= 0x32 && letters[scan - 0x10] != '\0')
        return K_ALT (letters[scan - 0x10]);
    if (scan >= 0x78 && scan <= 0x81)
        return K_ALT ("1234567890"[scan - 0x78]);
    if (scan >= 0x47 && scan <= 0x53 && (shift & KEY_SHIFT))
        return K_EXT | K_SHIFTED | (int) scan;
    return K_EXT | (int) scan;
}

/* ---- Maus: gibt es nicht ---- */

mouse_ev mouse;
void mouse_init (void) { }
void mouse_done (void) { }
int mouse_poll (void) { return 0; }

/* ---- Archive und Netzwerk: gibt es (noch) nicht ---- */

int vfs_is_arc (const char *path) { (void) path; return 0; }
int vfs_outside_dos (const char *path) { return vfs_is_net (path); }
int arc_name_known (const char *name) { (void) name; return 0; }
void vfs_arc_forget (void) { }

void smb_take_credentials (char *path) { (void) path; }
void ftp_take_credentials (char *path) { (void) path; }
void smb_hide_password (char *text, size_t size) { (void) text; (void) size; }
const char *smb_my_ip (void) { return ""; }
int smbnet_running (void) { return 0; }
int ftp_same_site (const char *a, const char *b) { (void) a; (void) b; return 0; }
int ftp_start_path (const char *url, char *out) { snprintf (out, NCN_PATH, "%s", url); return 0; }

/* ---- Pfade ---- */

void
_fixpath (const char *in, char *out)
{
    char full[PATH_SIZE];

    if ((int64_t) bdos_call2 (0x60, (uint64_t) in, (uint64_t) full) < 0)
        strcpy (full, in);
    strcpy (out, full);
}
