/* Retro-DOS, siehe README.md. SPDX-License-Identifier: MPL-2.0
 *
 * hexview.c: Datei als Hex-Zahlen zeigen und einzelne Bytes ändern. Ersetzt
 * hiew.c von NCN, das zusätzlich x86-Programme disassembliert. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ncn.h"
#include "vfile.h"

#define WIDTH 16
#define MAX_CHANGES 512

static struct change { long long off; int value; } changes[MAX_CHANGES];
static int nchanges;

static int
get_byte (vfile *f, long long off)
{
    int i;

    for (i = 0; i < nchanges; i++)
        if (changes[i].off == off)
            return changes[i].value;
    return vf_get (f, off);
}

static int
set_byte (long long off, int value)
{
    int i = 0;

    while (i < nchanges && changes[i].off != off)
        i++;
    if (i == MAX_CHANGES)
    {
        msg_info ("Hex", "Zu viele Änderungen, bitte zuerst speichern.");
        return -1;
    }
    changes[i].off = off;
    changes[i].value = value;
    if (i == nchanges)
        nchanges++;
    return 0;
}

static int
is_changed (long long off)
{
    int i;

    for (i = 0; i < nchanges; i++)
        if (changes[i].off == off)
            return 1;
    return 0;
}

/* Die geänderten Bytes an ihrem Platz in die Datei schreiben */
static int
save (vfile *f, const char *path)
{
    FILE *out;
    int i, ok = 1;

    vf_close (f);               /* zum Lesen offen: Schreiben wäre gesperrt */
    out = fopen (path, "r+b");
    if (out == NULL)
        ok = 0;
    for (i = 0; ok && i < nchanges; i++)
        ok = fseek (out, (long) changes[i].off, SEEK_SET) == 0 && fputc (changes[i].value, out) != EOF;
    if (out != NULL && fclose (out) != 0)
        ok = 0;
    if (!ok)
        msg_error ("Hex", "%s\nSpeichern fehlgeschlagen.", path);
    else
        nchanges = 0;
    return vf_open (f, path);
}

static void
draw (vfile *f, const char *path, long long top, long long cur, int edit, int ascii, int nibble)
{
    static const char *const keys[10] = { "", "", "Ändern", "", "Gehe", "", "", "", "Speich", "Beend." };
    char line[NCN_PATH + 40];
    int r, i, c, w = scr_cols / 10, rows = scr_rows - 2;

    snprintf (line, sizeof (line), " %s  %08llX / %08llX%s", path, cur, f->size, nchanges ? "  *" : "");
    scr_putsn (0, 0, C_VIEW_BAR, line, scr_cols);
    scr_fill (1, 0, rows, scr_cols, C_VIEW, ' ');
    scr_cursor (-1, 0);
    for (r = 0; r < rows; r++)
    {
        long long off = top + r * WIDTH;

        if (off >= f->size && off > 0)
            break;
        snprintf (line, sizeof (line), "%08llX", off);
        scr_puts (r + 1, 1, C_VIEW, line);
        for (i = 0; i < WIDTH; i++)
        {
            int b = off + i < f->size ? get_byte (f, off + i) : -1;
            int attr = is_changed (off + i) ? 0x1E : C_VIEW, x = 11 + i * 3 + (i >= 8);

            if (b < 0)
                break;
            if (off + i == cur)
                attr = C_VIEW_BAR;
            snprintf (line, sizeof (line), "%02X", b);
            scr_puts (r + 1, x, attr, line);
            scr_put (r + 1, 61 + i, attr, b);
            if (off + i == cur && edit)
                scr_cursor (r + 1, ascii ? 61 + i : x + nibble);
        }
    }
    scr_fill (scr_rows - 1, 0, 1, scr_cols, C_KEYNUM, ' ');
    for (i = 0, c = 0; i < 10; i++, c += w)
    {
        snprintf (line, sizeof (line), "%d", i + 1);
        scr_puts (scr_rows - 1, c, C_KEYNUM, line);
        scr_putsn (scr_rows - 1, c + (int) strlen (line), C_KEYTXT, tr (keys[i]), w - (int) strlen (line) - (i < 9));
    }
    scr_flush ();
}

static int
hex_digit (int k)
{
    if (k >= '0' && k <= '9')
        return k - '0';
    k |= 0x20;
    return k >= 'a' && k <= 'f' ? k - 'a' + 10 : -1;
}

/* Liefert die letzte Stelle, *f10 = 1 nach F10 */
long long
hiew_view (const char *path, int start_edit, long long start, int start_hex, int *f10)
{
    static vfile f;
    int rows = scr_rows - 2, page = rows * WIDTH, edit = start_edit, ascii = 0, nibble = 0;
    long long cur = start > 0 ? start : 0, top;

    (void) start_hex;
    nchanges = 0;
    if (vf_open (&f, path) != 0)
    {
        msg_error ("Hex", "%s\n%s", path, vfs_error ());
        return -1;
    }
    top = cur - cur % WIDTH;
    for (;;)
    {
        int key, digit;

        if (cur >= f.size)
            cur = f.size - 1;
        if (cur < 0)
            cur = 0;
        if (cur < top)
            top = cur - cur % WIDTH;
        if (cur >= top + page)
            top = cur - cur % WIDTH - page + WIDTH;
        draw (&f, path, top, cur, edit, ascii, nibble);
        if (vf_take_error (&f))
        {
            msg_error ("Hex", "%s\nLesefehler", path);
            break;
        }
        key = kbd_get ();
        digit = hex_digit (key);
        if (edit && f.size > 0 && ascii && key >= ' ' && key < 256)
        {
            if (set_byte (cur, key) == 0)
                cur++;
            continue;
        }
        if (edit && f.size > 0 && !ascii && digit >= 0)
        {
            int b = get_byte (&f, cur);

            if (set_byte (cur, nibble ? (b & 0xF0) | digit : (b & 0x0F) | digit << 4) != 0)
                continue;
            if (nibble)
                cur++;
            nibble = !nibble;
            continue;
        }
        nibble = 0;
        switch (key)
        {
        case K_LEFT: cur--; break;
        case K_RIGHT: cur++; break;
        case K_UP: if (cur >= WIDTH) cur -= WIDTH; break;
        case K_DOWN: if (cur + WIDTH < f.size) cur += WIDTH; break;
        case K_PGUP: top = top > page ? top - page : 0; cur -= page; break;
        case K_PGDN:
            if (top + page < f.size)
                top += page;
            cur += page;
            break;
        case K_HOME: cur -= cur % WIDTH; break;
        case K_END: cur += WIDTH - 1 - cur % WIDTH; break;
        case K_CHOME: case K_CPGUP: cur = 0; break;
        case K_CEND: case K_CPGDN: cur = f.size - 1; break;
        case K_TAB: ascii = !ascii; break;
        case K_F (3): edit = !edit; break;
        case K_F (5):
            {
                char buf[24] = "";

                if (input_box ("Gehe zu", "Position (hexadezimal):", buf, sizeof (buf), 0) && buf[0] != '\0')
                    cur = (long long) strtoul (buf, NULL, 16);
            }
            break;
        case K_F (9):
            if (nchanges > 0 && save (&f, path) != 0)
                return cur;
            break;
        case K_ESC: case K_F (10): case K_F (4):
            if (nchanges > 0)
            {
                int r = msg_box ("Hex", "Die Änderungen speichern?", "&Ja|&Nein|&Abbruch", 0);

                if (r != 0 && r != 1)
                    break;
                if (r == 0 && (save (&f, path) != 0 || nchanges > 0))
                    break;
            }
            vf_close (&f);
            if (f10 != NULL)
                *f10 = key == K_F (10);
            return cur;
        }
    }
    vf_close (&f);
    return cur;
}
