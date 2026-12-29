/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * NCN - Hauptprogramm: Panels, Befehlszeile, Tastenleiste, Tastenkürzel und
 * die Befehle der Menüleiste (Struktur wie Norton Commander 5.5).
 */
#include <ctype.h>
#include <dir.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "codepage.h"
#include "ncn.h"
#include "retrodos.h"

extern char tool_cmds[32][160];

static char cmdline[256];
static int cmdpos;
static char history[20][256];
static int nhistory, hist_pos = -1;
static int last_menu = 1;
static int quit_now;

/* ------------------------------------------------------------------ Hilfen */

unsigned long
ncn_free_memory (void)
{
    return coreleft ();
}

int
ncn_menu_checked (int cmd)
{
    panel *p = (cmd & CMD_RIGHT) ? &pnl[1] : &pnl[0];

    switch (cmd & ~CMD_RIGHT)
    {
    case CMD_BRIEF: return p->mode == PM_BRIEF;
    case CMD_FULL: return p->mode == PM_FULL;
    case CMD_WIDE: return p->mode == PM_WIDE;
    case CMD_INFO: return p->mode == PM_INFO;
    case CMD_TREE: return p->mode == PM_TREE;
    case CMD_QUICKVIEW: return p->mode == PM_QUICK;
    case CMD_ONOFF: return p->on;
    case CMD_SORT_NAME: return p->sort == PS_NAME;
    case CMD_SORT_EXT: return p->sort == PS_EXT;
    case CMD_SORT_TIME: return p->sort == PS_TIME;
    case CMD_SORT_SIZE: return p->sort == PS_SIZE;
    case CMD_SORT_UNSORTED: return p->sort == PS_UNSORTED;
    }
    return 0;
}

static panel *
act (void)
{
    return &pnl[active];
}

static panel *
other (void)
{
    return &pnl[1 - active];
}

/* Prompt wie im NC: aktueller Pfad + ">" */
static void
prompt_text (char *out, size_t size)
{
    snprintf (out, size, "%s>", act ()->path);
}

static void
draw_keybar (int shift)
{
    /* deutsch wie im Norton Commander: 1Hilfe 2Benutz 3Anz. 4Bearb. 5Kopie 6UmbBew 7VerzEr 8Lösche 9Menü 10Beend. */
    static const char *normal[10] = { "Hilfe", "Benutz", "Anz.", "Bearb.", "Kopie", "UmbBew", "VerzEr",
                                      "Lösche", "Menü", "Beend." };
    static const char *alt[10] = { "Links", "Rechts", "Anz..", "Bear..", "", "", "Suchen", "Verlf",
                                   "", "Baum" };
    static const char *ctrl[10] = { "Links", "Rechts", "Name", "Erweit", "Zeit", "Größe", "Unsort",
                                    "", "", "" };
    static const char *shf[10] = { "", "", "", "", "", "", "", "", "Konfig", "" };
    const char *const *t = normal;
    int i, c = 0, w = scr_cols / 10, row = scr_rows - 1;

    if (shift & 0x08)
        t = alt;
    else if (shift & 0x04)
        t = ctrl;
    else if (shift & 0x03)
        t = shf;
    scr_fill (row, 0, 1, scr_cols, C_KEYNUM, ' ');
    for (i = 0; i < 10; i++)
    {
        char num[4];
        int nl;

        snprintf (num, sizeof (num), "%d", i + 1);
        nl = (int) strlen (num);
        scr_puts (row, c, C_KEYNUM, num);
        scr_putsn (row, c + nl, C_KEYTXT, tr (t[i]), (i == 9 ? scr_cols - c : w) - nl - (i < 9 ? 1 : 0));
        c += w;
    }
}

static void
draw_cmdline (void)
{
    char pr[NCN_PATH + 2];
    int row = scr_rows - 2, pl, avail, scroll = 0;
    int len = (int) strlen (cmdline);

    prompt_text (pr, sizeof (pr));
    pl = (int) strlen (pr);
    if (pl > scr_cols / 2)
    {
        /* langer Pfad: vorne kürzen */
        memmove (pr + 3, pr + pl - scr_cols / 2 + 3, (size_t) (scr_cols / 2 - 3 + 1));
        memcpy (pr, "...", 3);
        pl = (int) strlen (pr);
    }
    scr_fill (row, 0, 1, scr_cols, C_CMDLINE, ' ');
    scr_puts (row, 0, C_CMDLINE, pr);
    avail = scr_cols - pl - 1;
    if (cmdpos > avail)
        scroll = cmdpos - avail;
    scr_putsn (row, pl, C_CMDLINE, cmdline + (scroll < len ? scroll : len), avail + 1);
    scr_cursor (row, pl + cmdpos - scroll);
}

void
redraw_all (void)
{
    tree_sync ();
    if (panels_visible)
    {
        scr_fill (0, 0, scr_rows - 2, scr_cols, 0x07, ' ');
        panel_draw (&pnl[0], active == 0);
        panel_draw (&pnl[1], active == 1);
        if (!pnl[0].on && !pnl[1].on)
            scr_draw_user_screen ();
        else if (cfg.menubar)
            menu_draw_idle ();
    }
    else
        scr_draw_user_screen ();
    draw_cmdline ();
    draw_keybar (kbd_shift () & 0x0F);
}

/* Auf eine Taste warten; die Tastenleiste folgt Alt/Strg/Shift */
static int
wait_key (void)
{
    int last = kbd_shift () & 0x0F;

    while (!kbd_hit ())
    {
        int sh = kbd_shift () & 0x0F, m = mouse_poll ();

        if (m != 0)
            return m;

        if (sh != last)
        {
            draw_keybar (sh);
            scr_flush ();
            last = sh;
        }
        /* Uhr in der Menüleiste: einmal je Sekunde nachsehen, bei neuer Minute zeichnen */
        if (cfg.menubar && panels_visible && (pnl[0].on || pnl[1].on))
        {
            static unsigned long last_tick;
            static int last_min = -1;
            unsigned long tick = clock ();

            if (tick - last_tick >= 100)
            {
                int mn = (int) ((time (NULL) / 60) % 60);

                last_tick = tick;
                if (mn != last_min)
                {
                    last_min = mn;
                    menu_draw_idle ();
                    scr_flush ();
                }
            }
        }
    }
    return kbd_get ();
}

/* Aktiv sein kann nur eine eingeschaltete Dateiliste oder ein Baum (nicht
 * Info/Quick view) */
static int
is_list_panel (const panel *p)
{
    return p->on && (p->mode == PM_BRIEF || p->mode == PM_FULL || p->mode == PM_WIDE || p->mode == PM_TREE);
}

/* Das Tree-Panel, sichtbar: Dort wirken die Pfeiltasten auf den Baum */
static int
tree_active (const panel *p)
{
    return panels_visible && p->on && p->mode == PM_TREE;
}

/* Läuft nach jedem Befehl: Solange es eine Dateiliste gibt, ist sie das aktive
 * Panel. Sonst wirkten Enter, F5, F8 ... auf einen Cursor, den niemand sieht
 * (Info-Panel, ausgeschaltetes Panel). */
static void
fix_active (void)
{
    if (!is_list_panel (act ()) && is_list_panel (other ()))
        active = 1 - active;
}

static void
reread_both (void)
{
    panel_invalidate_cache ();
    tree_invalidate ();
    vfs_local_changed ();       /* auch die selbst gelesenen Verzeichnisse neu holen */
    if (pnl[0].on)
        panel_read (&pnl[0], NULL);
    if (pnl[1].on)
        panel_read (&pnl[1], NULL);
}

/* ------------------------------------------------------------------ Programme */

/* Ordner des Panels zum aktuellen DOS-Verzeichnis machen. 0 = erledigt (bei
 * einer Freigabe gibt es nichts zu tun), -1 = der Ordner lässt sich nicht
 * betreten (gelöscht, umbenannt, Pfad für DOS zu lang). */
static int
chdir_local (const char *path)
{
    if (vfs_outside_dos (path) || path[0] == '\0')
        return 0;
    if (!path_is_abs (path))
        return -1;
    setdisk (toupper ((unsigned char) path[0]) - 'A');
    return chdir (path) == 0 ? 0 : -1;
}

int
run_command (const char *cmd, int wait_after)
{
    int rc;
    char pr[NCN_PATH + 2];

    /* COMMAND.COM nimmt 254 Zeichen. Nie einen abgeschnittenen Befehl starten */
    if (strlen (cmd) > 240)
    {
        msg_error ("Fehler", "Der Befehl ist zu lang.");
        return -1;
    }
    /* Nie in einem anderen Ordner ausführen, als die Befehlszeile anzeigt:
     * "del *.bak" träfe sonst das zuletzt benutzte Verzeichnis. */
    if (chdir_local (act ()->path) != 0)
    {
        msg_error ("Fehler", "%s\nDer Ordner lässt sich nicht betreten.\n"
                   "Der Befehl wurde nicht ausgeführt.", act ()->path);
        return -1;
    }
    prompt_text (pr, sizeof (pr));
    mouse_done ();              /* das Programm hat die Maus für sich */
    scr_show_user_screen ();
    printf ("%s%s\n", vfs_outside_dos (act ()->path) ? "" : pr, cmd);
    fflush (stdout);
    rc = system (cmd);
    if (wait_after)
    {
        printf (tr ("\nWeiter mit beliebiger Taste..."));
        fflush (stdout);
        kbd_get ();
        printf ("\n");
    }
    fflush (stdout);
    if (scr_after_program (cfg.lines))
        panel_layout ();
    mouse_init ();
    vfs_local_changed ();       /* das Programm kann auf der Platte alles geändert haben */
    reread_both ();
    return rc;
}

/* Datei src nach dst kopieren (lokal oder Freigabe, beliebig gemischt).
 * 0 = vollständig kopiert. Sonst steht der Grund in vfs_error und dst ist
 * unvollständig; was damit geschieht, entscheidet der Aufrufer. */
static int
copy_file (const char *src, const char *dst)
{
    vfs_ops *in = vfs_for (src), *out = vfs_for (dst);
    void *hi, *ho;
    static char buf[32768];
    char err[300] = "";
    long n;

    hi = in->open (src, 0);
    if (hi == NULL)
        return -1;
    ho = out->open (dst, 1);
    if (ho == NULL)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        in->close (hi);
        vfs_set_error ("%s", err);
        return -1;
    }
    while ((n = in->read (hi, buf, sizeof (buf))) > 0)
        if (out->write (ho, buf, n) != n)
        {
            n = -1;
            break;
        }
    if (n < 0)
        snprintf (err, sizeof (err), "%s", vfs_error ());
    in->close (hi);
    if (out->close (ho) != 0 && n >= 0)
        return -1;          /* Fehler beim Schließen: Der Text steht schon in vfs_error */
    if (n < 0)
    {
        vfs_set_error ("%s", err);
        return -1;
    }
    return 0;
}

/* Netzdatei nach %TEMP%\NCN holen, damit DOS-Programme sie öffnen können;
 * local (size Bytes) bekommt den Pfad der Kopie. Sie heißt NCNnnnnn.EXT: Der
 * Name auf dem Server kann Leerzeichen oder Zeichen enthalten, die auf der
 * DOS-Befehlszeile etwas anderes bedeuten oder die DOS nicht kennt. Die
 * Endung bleibt (gekürzt), weil Programme daran den Dateityp erkennen. */
int
copy_to_temp (const char *src, char *local, size_t size)
{
    static unsigned serial;
    const char *tmp = getenv ("TEMP"), *dot = strrchr (path_base (src), '.');
    char dir[NCN_PATH], path[NCN_PATH], name[16], ext[5] = "", err[300];
    fentry st;
    int i = 0, tries;

    if (tmp == NULL)
        tmp = getenv ("TMP");
    if (tmp == NULL)
        tmp = ncn_dir;
    if (path_join (dir, tmp, "NCN") != 0)
    {
        vfs_set_error ("Der Pfad in TEMP ist zu lang");
        return -1;
    }
    vfs_local.mkdir (dir);
    if (dot != NULL)
        for (dot++; *dot != '\0' && i < 3; dot++)
            if ((*dot >= 'A' && *dot <= 'Z') || (*dot >= 'a' && *dot <= 'z')
                || (*dot >= '0' && *dot <= '9') || *dot == '_')
                ext[1 + i++] = *dot;
    if (i > 0)
        ext[0] = '.';
    for (tries = 0;; tries++)
    {
        snprintf (name, sizeof (name), "NCN%05u%s", serial++ % 100000u, ext);
        if (tries >= 100000 || path_join (path, dir, name) != 0 || strlen (path) >= size)
        {
            vfs_set_error ("Kein freier Dateiname in %s", dir);
            return -1;
        }
        if (vfs_local.stat (path, &st) != 0)
            break;          /* den Namen gibt es noch nicht */
    }
    if (copy_file (src, path) != 0)
    {
        /* keine halbe Datei in TEMP liegen lassen */
        snprintf (err, sizeof (err), "%s", vfs_error ());
        vfs_local.unlink (path);
        vfs_set_error ("%s", err);
        return -1;
    }
    strcpy (local, path);
    if (vfs_for (src)->stat (src, &st) == 0 && st.mtime != 0)
        vfs_local.settime (local, st.mtime);
    return 0;
}

/* Geänderte lokale Kopie zurück auf die Freigabe. Sie wird zuerst unter einem
 * Hilfsnamen im selben Ordner abgelegt und ersetzt das Original erst, wenn sie
 * vollständig angekommen ist: Reißt die Verbindung beim Schreiben ab, ist das
 * Original noch ganz. 0 = ersetzt; sonst Grund in vfs_error. */
static int
write_back (const char *local, const char *dst)
{
    char dir[NCN_PATH], tmp[NCN_PATH], err[300];
    vfs_ops *v = vfs_for (dst);
    fentry st;
    int have_attr;

    snprintf (dir, sizeof (dir), "%s", dst);
    if (!path_parent (dir, NULL) || path_join (tmp, dir, "NCNTMP.$$$") != 0)
    {
        vfs_set_error ("Der Pfad ist zu lang");
        return -1;
    }
    have_attr = v->stat (dst, &st) == 0;
    v->unlink (tmp);        /* Rest eines früheren Versuchs */
    if (copy_file (local, tmp) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        v->unlink (tmp);
        vfs_set_error ("%s", err);
        return -1;
    }
    if (v->unlink (dst) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        v->unlink (tmp);
        vfs_set_error ("Das Original lässt sich nicht ersetzen:\n%s", err);
        return -1;
    }
    if (v->rename (tmp, dst) != 0)
    {
        snprintf (err, sizeof (err), "%s", vfs_error ());
        vfs_set_error ("%s\nDie neue Fassung liegt als NCNTMP.$$$ im selben Ordner", err);
        return -1;
    }
    if (have_attr && (st.attr & (A_HIDDEN | A_SYSTEM)))
        v->setattr (dst, st.attr & ~A_DIR);
    return 0;
}

/* !.! = Dateiname mit Endung, ! = ohne Endung, !: = Laufwerk, !\ = Pfad */
static void
expand_macros (const char *in, const char *file, char *out, size_t size)
{
    size_t o = 0;
    char base[NCN_NAMELEN], dosfile[NCN_PATH];
    const char *dot;

    /* DOS-Programme kennen eine Datei mit langem Namen nur unter ihrem kurzen */
    if (file[0] != '\0' && !vfs_is_net (file) && vfs_dos_path (file, dosfile) == 0)
        file = dosfile;
    snprintf (base, sizeof (base), "%s", path_base (file));
    dot = strrchr (base, '.');
    while (*in && o + 1 < size)
    {
        if (in[0] == '!' && in[1] == '.' && in[2] == '!')
        {
            o += (size_t) snprintf (out + o, size - o, "%s", file);
            in += 3;
        }
        else if (in[0] == '!' && in[1] == ':')
        {
            o += (size_t) snprintf (out + o, size - o, "%.2s", file);
            in += 2;
        }
        else if (in[0] == '!' && in[1] == '\\')
        {
            char d[NCN_PATH];

            snprintf (d, sizeof (d), "%s", file);
            path_parent (d, NULL);
            /* ohne Datei ist d leer: nicht hinter dem Ende lesen */
            if (strlen (d) >= 2)
                o += (size_t) snprintf (out + o, size - o, "%s", d + 2);
            in += 2;
        }
        else if (in[0] == '!')
        {
            o += (size_t) snprintf (out + o, size - o, "%.*s",
                                    dot != NULL ? (int) (dot - base) : (int) strlen (base), base);
            in++;
        }
        else
            out[o++] = *in++;
    }
    if (o >= size)
        o = size - 1;
    out[o] = '\0';
}

/* Dateizuordnung aus NCN.EXT. Zeilen: "exe com: befehl !.!" (Enter),
 * "F3 exe dll: hiew !.!" (Ansehen), "F4 txt: edit !.!" (Bearbeiten). */
static int
ext_lookup (const char *name, const char *which, char *cmd, size_t size)
{
    char path[NCN_PATH], line[300];
    const char *ext = strrchr (name, '.');
    FILE *f;
    int found = 0, rc;

    ext = (ext != NULL) ? ext + 1 : "";
    if (path_join (path, ncn_dir, "NCN.EXT") != 0)
        return 0;
    f = fopen (path, "r");
    if (f == NULL)
        return 0;
    while (!found && (rc = read_line (f, line, sizeof (line))) != 0)
    {
        char *colon, *p, *tok;
        int is_key = 0;

        /* rc < 0: überlange Zeile. Ihr Ende als eigene Zeile zu lesen, hieße
         * einen Befehlsrest einer fremden Endung zuzuordnen. */
        if (rc < 0 || line[0] == ';' || line[0] == '\0')
            continue;
        colon = strchr (line, ':');
        if (colon == NULL)
            continue;
        *colon = '\0';
        p = line;
        while (*p == ' ')
            p++;
        if ((p[0] == 'F' || p[0] == 'f') && (p[1] == '3' || p[1] == '4') && p[2] == ' ')
        {
            is_key = 1;
            if (which == NULL || toupper ((unsigned char) which[1]) != p[1])
                continue;
            p += 3;
        }
        if (!is_key && which != NULL)
            continue;
        for (tok = strtok (p, " ,"); tok != NULL; tok = strtok (NULL, " ,"))
            if (str_icmp (tok, ext) == 0 || strcmp (tok, "*") == 0)
            {
                const char *c = colon + 1;

                while (*c == ' ')
                    c++;
                snprintf (cmd, size, "%s", c);
                found = 1;
                break;
            }
    }
    fclose (f);
    return found;
}

/* Externes Programm auf eine Datei anwenden; Dateien im Netz und in Archiven
 * laufen über TEMP */
static void
run_on_file (const char *cmdtpl, const char *path, int may_change)
{
    char local[NCN_PATH], cmd[600];
    fentry before, after;
    int keep_local = 0;

    if (vfs_outside_dos (path))
    {
        msg_status (vfs_is_arc (path) ? "Archiv" : "Netzwerk", "Datei wird nach TEMP geholt...");
        if (copy_to_temp (path, local, sizeof (local)) != 0)
        {
            msg_error ("Fehler", "%s\n%s", path, vfs_error ());
            return;
        }
    }
    else
        snprintf (local, sizeof (local), "%s", path);
    vfs_local.stat (local, &before);
    expand_macros (cmdtpl, local, cmd, sizeof (cmd));
    run_command (cmd, 0);
    if (vfs_outside_dos (path))
    {
        if (may_change && !vfs_is_arc (path) && vfs_local.stat (local, &after) == 0
            && (after.mtime != before.mtime || after.size != before.size))
        {
            if (msg_box ("Netzwerk", "Die Datei wurde geändert.\nAuf die Freigabe zurückschreiben?",
                         "&Ja|&Nein", 0) == 0)
            {
                if (write_back (local, path) != 0)
                {
                    /* Die Änderungen gibt es jetzt nur in der lokalen Kopie:
                     * behalten und sagen, wo sie liegt */
                    msg_error ("Fehler", "%s\n%s\n\nDie geänderte Datei bleibt erhalten:\n%s", path,
                               vfs_error (), local);
                    keep_local = 1;
                }
                reread_both ();
            }
        }
        if (!keep_local)
            vfs_local.unlink (local);
    }
}

static int
is_program (const char *name)
{
    const char *ext = strrchr (name, '.');

    return ext != NULL && (str_icmp (ext, ".exe") == 0 || str_icmp (ext, ".com") == 0
                           || str_icmp (ext, ".bat") == 0);
}

static void
history_add (const char *cmd)
{
    int i;

    if (cmd[0] == '\0')
        return;
    for (i = 0; i < nhistory; i++)
        if (strcmp (history[i], cmd) == 0)
            break;
    if (i == nhistory && nhistory < 20)
        nhistory++;
    else if (i == nhistory)
        i = 19;
    for (; i > 0; i--)
        memcpy (history[i], history[i - 1], sizeof (history[i]));
    snprintf (history[0], sizeof (history[0]), "%s", cmd);
}

/* Beginnt cmd mit "cd" oder "chdir" (Schreibweise egal), gefolgt von Ende,
 * Leerzeichen, '\', '/' oder '.' (cd.. cd\dos cd/x wie bei COMMAND.COM)?
 * Liefert dann das Argument, sonst NULL. Der Ordnerwechsel muss hier erkannt
 * werden: An DOS weitergereicht, änderte er das Panel nicht. */
static char *
cd_argument (char *cmd)
{
    size_t n;

    if (str_nicmp (cmd, "chdir", 5) == 0)
        n = 5;
    else if (str_nicmp (cmd, "cd", 2) == 0)
        n = 2;
    else
        return NULL;
    if (cmd[n] != '\0' && cmd[n] != ' ' && cmd[n] != '\\' && cmd[n] != '/' && cmd[n] != '.')
        return NULL;
    cmd += n;
    while (*cmd == ' ')
        cmd++;
    return cmd;
}

/* Befehlszeile ausführen; cd und X: wirken auf das aktive Panel */
static void
exec_cmdline (void)
{
    char cmd[256], *p, *arg;

    snprintf (cmd, sizeof (cmd), "%s", cmdline);
    for (p = cmd + strlen (cmd); p > cmd && p[-1] == ' '; p--)
        p[-1] = '\0';
    p = cmd;
    while (*p == ' ')
        p++;
    if (*p == '\0')
        return;
    {
        /* "cd //benutzer:kennwort@server/...": Kennwort nicht in den Verlauf */
        char shown[sizeof (cmd)];

        snprintf (shown, sizeof (shown), "%s", p);
        smb_hide_password (shown, sizeof (shown));
        history_add (shown);
    }
    hist_pos = -1;
    cmdline[0] = '\0';
    cmdpos = 0;

    if (isalpha ((unsigned char) p[0]) && p[1] == ':' && p[2] == '\0')
    {
        char np[8];

        snprintf (np, sizeof (np), "%c:\\", toupper ((unsigned char) p[0]));
        if (drive_exists (toupper ((unsigned char) p[0]) - 'A' + 1))
        {
            char cwd[NCN_PATH];

            if (getcwd_drive (toupper ((unsigned char) p[0]) - 'A' + 1, cwd, sizeof (cwd)) == 0)
                panel_chdir (act (), cwd);
            else
                panel_chdir (act (), np);
        }
        else
            msg_error ("Fehler", "Laufwerk %s gibt es nicht", p);
        return;
    }
    arg = cd_argument (p);
    if (arg != NULL)
    {
        char np[NCN_PATH];

        if (*arg == '\0')
        {
            msg_info ("cd", "%s", act ()->path);
            return;
        }
        if (vfs_is_net (arg) || (isalpha ((unsigned char) arg[0]) && arg[1] == ':'))
            snprintf (np, sizeof (np), "%s", arg);
        else if ((arg[0] == '\\' || arg[0] == '/') && !vfs_is_net (act ()->path))
            snprintf (np, sizeof (np), "%.2s%s", act ()->path, arg);
        else if (path_join (np, act ()->path, arg) != 0)
        {
            msg_error ("Fehler", "Der Pfad ist zu lang.");
            return;
        }
        panel_go (act (), np);
        return;
    }
    if (vfs_outside_dos (act ()->path))
    {
        /* DOS-Programme kennen weder //server- noch Archivpfade */
        char local[NCN_PATH];

        if (getcwd (local, sizeof (local)) == NULL)
            strcpy (local, "?");
        if (msg_box ("Befehl", vfs_is_arc (act ()->path)
                     ? "Das Fenster zeigt ein Archiv. DOS-Befehle laufen\n"
                     "im zuletzt benutzten lokalen Ordner. Trotzdem ausführen?"
                     : "Das Fenster zeigt eine Freigabe. DOS-Befehle laufen\n"
                     "im zuletzt benutzten lokalen Ordner. Trotzdem ausführen?", "&Ja|&Nein", 0) != 0)
            return;
    }
    run_command (p, 0);
}

static void
enter_on_file (void)
{
    fentry *e = panel_usable (act ()) ? panel_current (act ()) : NULL;
    char path[NCN_PATH], cmd[300];

    if (e == NULL || (e->attr & A_DIR))
        return;
    if (path_join (path, act ()->path, e->name) != 0)
    {
        msg_error ("Fehler", "Der Pfad ist zu lang:\n%s", e->name);
        return;
    }
    /* ZIP, 7z, RAR: hineinsehen wie in einen Ordner */
    if (arc_name_known (e->name))
    {
        panel_enter_archive (act (), e);
        return;
    }
    if (ext_lookup (e->name, NULL, cmd, sizeof (cmd)))
    {
        run_on_file (cmd, path, 1);
        return;
    }
    if (!is_program (e->name))
        return;
    if (vfs_is_arc (path))
    {
        if (msg_box ("Archiv", "Programme in Archiven laufen nicht direkt.\n"
                     "Nur diese Datei nach TEMP auspacken und dort starten?", "&Ja|&Nein", 0) != 0)
            return;
        run_on_file ("!.!", path, 0);
        return;
    }
    if (vfs_is_net (path))
    {
        if (msg_box ("Netzwerk", "Programme auf Freigaben laufen nicht direkt.\n"
                     "Nach TEMP kopieren und dort starten?", "&Ja|&Nein", 0) != 0)
            return;
        run_on_file ("!.!", path, 0);
        return;
    }
    history_add (e->name);
    /* mit vollem Pfad starten: Der bloße Name fände auch ein gleichnamiges
     * Programm im Suchpfad oder einen internen DOS-Befehl */
    {
        char dpath[NCN_PATH];

        if (vfs_dos_path (path, dpath) != 0)
        {
            msg_error ("Fehler", "%s\n%s", path, vfs_error ());
            return;
        }
        run_command (dpath, 0);
    }
}

/* ------------------------------------------------------------------ Befehle */

static void
select_dialog (int select)
{
    static char pat[64] = "*.*";

    if (input_box (select ? "Markieren" : "Abwählen", select ? "Dateien markieren:" : "Markierung aufheben:",
                   pat, sizeof (pat), 0))
        panel_select_pattern (act (), pat, select);
}

static void
filter_dialog (panel *p)
{
    char pat[64];

    snprintf (pat, sizeof (pat), "%s", p->filter);
    if (input_box ("Filter", "Nur diese Dateien anzeigen (z. B. *.txt;*.doc):", pat, sizeof (pat), 0))
    {
        if (pat[0] == '\0')
            strcpy (pat, "*.*");
        snprintf (p->filter, sizeof (p->filter), "%s", pat);
        panel_read (p, NULL);
    }
}

static void
help_screen (void)
{
    char text[1500];

    snprintf (text, sizeof (text),
             "F3 Ansehen (dort F4 Hex)  F4 Bearbeiten  F5 Kopieren\n"
             "F6 Verschieben  F7 Ordner  F8 Löschen  F9 Menü  F10 Beenden\n"
             "Einfg markieren, + - * Gruppe markieren/abwählen/umkehren\n"
             "Tab Fenster wechseln, Alt-F1/F2 Laufwerk\n"
             "Alt-F10 Verzeichnisbaum, Shift-F9 Einstellungen\n"
             "Strg-O Fenster aus, Strg-U tauschen, Strg-L Info\n"
             "Strg-Q Schnellansicht, Alt-F7 Datei suchen\n"
             "Strg-F1/F2 Fenster ein/aus, Strg-F3..F7 Sortierung\n"
             "Alt-Buchstabe Schnellsuche, Strg-Enter Name in Befehlszeile\n"
             "Strg-E/Strg-X vorige/nächste Befehlszeile, Alt-F8 Liste\n"
             "\n"
             "NCN %s  (c) 2026 Kopf2k  -  Lizenz: MPL 2.0\n"
             "Quelltext: sourceforge.net/projects/dos-smb-commander\n"
             "Für Retro-DOS angepasst: github.com/hgesser/retro-dos",
             NCN_VERSION);
    msg_box ("Hilfe", text, "&OK", 0);
}

/* Befehl aus dem User-Menü oder dem Tools-Menü ausführen. Enthält er ein
 * Makro ('!'), braucht er die Datei unter dem Cursor - und die muss der
 * Benutzer sehen können; ohne sie wird nichts ausgeführt. */
static void
run_menu_command (const char *tpl)
{
    fentry *e = panel_usable (act ()) ? panel_current (act ()) : NULL;
    char file[NCN_PATH] = "", cmd[600];

    if (strchr (tpl, '!') != NULL)
    {
        if (e == NULL)
        {
            msg_info ("Benutzermenü", "Dieser Eintrag braucht eine Datei unter dem Cursor.");
            return;
        }
        if (path_join (file, act ()->path, e->name) != 0)
        {
            msg_error ("Fehler", "Der Pfad ist zu lang:\n%s", e->name);
            return;
        }
        if (vfs_outside_dos (file))
        {
            run_on_file (tpl, file, 1);
            return;
        }
    }
    expand_macros (tpl, file, cmd, sizeof (cmd));
    run_command (cmd, 1);
}

static void
user_menu (void)
{
    char path[NCN_PATH], line[256];
    static char names[32][64], cmds[32][192];
    const char *items[32];
    FILE *f = NULL;
    int n = 0, sel, rc;

    if (path_join (path, ncn_dir, "NCN.MNU") == 0)
        f = fopen (path, "r");
    if (f != NULL)
    {
        while (n < 32 && (rc = read_line (f, line, sizeof (line))) != 0)
        {
            char *semi;

            if (rc < 0)
                continue;       /* überlange Zeile: nicht in Stücken deuten */
            semi = strchr (line, ';');
            if (semi == NULL || line[0] == '\0' || line[0] == ';' || line[0] == '#')
                continue;
            *semi = '\0';
            snprintf (names[n], sizeof (names[n]), "%s", line);
            snprintf (cmds[n], sizeof (cmds[n]), "%s", semi + 1);
            items[n] = names[n];
            n++;
        }
        fclose (f);
    }
    if (n == 0)
    {
        msg_info ("Benutzermenü", "NCN.MNU ist leer.\nFormat: Name;Befehl  (!.! = aktuelle Datei)\n"
                  "Bearbeiten: F9 > Befehle > Menüdatei bearbeiten");
        return;
    }
    sel = list_box ("Benutzermenü", items, n, 0);
    if (sel >= 0)
        run_menu_command (cmds[sel]);
}

static void
history_list (void)
{
    const char *items[20];
    int i, sel;

    if (nhistory == 0)
    {
        msg_info ("Verlauf", "Noch keine Befehle.");
        return;
    }
    for (i = 0; i < nhistory; i++)
        items[i] = history[i];
    sel = list_box ("Verlauf", items, nhistory, 0);
    if (sel >= 0)
    {
        snprintf (cmdline, sizeof (cmdline), "%s", history[sel]);
        cmdpos = (int) strlen (cmdline);
    }
}

static void
swap_panels (void)
{
    panel t = pnl[0];
    int l0 = pnl[0].left, w0 = pnl[0].width, l1 = pnl[1].left, w1 = pnl[1].width;

    pnl[0] = pnl[1];
    pnl[1] = t;
    pnl[0].left = l0;
    pnl[0].width = w0;
    pnl[1].left = l1;
    pnl[1].width = w1;
    active = 1 - active;
}

static int
cmp_entry_names (const void *a, const void *b)
{
    return str_icmp ((*(fentry *const *) a)->name, (*(fentry *const *) b)->name);
}

/* Die Dateien (ohne Ordner) eines Panels als nach Namen sortierte Zeigerliste */
static fentry **
sorted_files (panel *p, int *count)
{
    fentry **v = malloc ((size_t) (p->n + 1) * sizeof (fentry *));
    int i, n = 0;

    if (v == NULL)
        return NULL;
    for (i = 0; i < p->n; i++)
        if (!(p->e[i].attr & A_DIR))
            v[n++] = &p->e[i];
    qsort (v, (size_t) n, sizeof (fentry *), cmp_entry_names);
    *count = n;
    return v;
}

static void
compare_dirs (void)
{
    panel *a = &pnl[0], *b = &pnl[1];
    fentry **fa, **fb;
    int i, j, na = 0, nb = 0, ca = 0, cb = 0;

    msg_status ("Compare directories", "Ordner werden verglichen...");
    fa = sorted_files (a, &ca);
    fb = sorted_files (b, &cb);
    if (fa == NULL || fb == NULL)
    {
        free (fa);
        free (fb);
        msg_error ("Fehler", "Zu wenig Speicher");
        return;
    }
    for (i = 0; i < a->n; i++)
        a->e[i].marked = 0;
    for (j = 0; j < b->n; j++)
        b->e[j].marked = 0;
    /* Beide Listen sind sortiert und werden gemeinsam durchlaufen. Jede Datei
     * in der anderen Liste zu suchen, dauerte bei zwei großen Ordnern Minuten. */
    i = j = 0;
    while (i < ca || j < cb)
    {
        int c = i >= ca ? 1 : j >= cb ? -1 : str_icmp (fa[i]->name, fb[j]->name);

        if (c < 0)
            fa[i++]->marked = 1;        /* gibt es nur links */
        else if (c > 0)
            fb[j++]->marked = 1;        /* gibt es nur rechts */
        else
        {
            fentry *x = fa[i++], *y = fb[j++];

            if (x->mtime > y->mtime + 2)
                x->marked = 1;
            else if (y->mtime > x->mtime + 2)
                y->marked = 1;
            else if (x->size != y->size)
                x->marked = y->marked = 1;
        }
    }
    free (fa);
    free (fb);
    /* Zähler neu: über Select-Funktionen mit leerem Muster geht es nicht, also direkt */
    a->nmarked = b->nmarked = 0;
    a->msize = b->msize = 0;
    for (i = 0; i < a->n; i++)
        if (a->e[i].marked)
            na++, a->msize += a->e[i].size;
    for (j = 0; j < b->n; j++)
        if (b->e[j].marked)
            nb++, b->msize += b->e[j].size;
    a->nmarked = na;
    b->nmarked = nb;
    if (na == 0 && nb == 0)
        msg_info ("Compare directories", "Keine Unterschiede.");
}

static void
dir_info (void)
{
    panel *p = act ();
    int i, nd = 0, nf = 0;
    unsigned long long total = 0, fr = 0, all = 0;
    char a[24], b[24], c[24];

    for (i = 0; i < p->n; i++)
    {
        if (strcmp (p->e[i].name, "..") == 0)
            continue;
        if (p->e[i].attr & A_DIR)
            nd++;
        else
            nf++, total += p->e[i].size;
    }
    fmt_size (a, total, 20);
    if (vfs_for (p->path)->freespace (p->path, &fr, &all) != 0)
        fr = all = 0;
    fmt_size (b, fr, 20);
    fmt_size (c, all, 20);
    msg_info ("Verzeichnisinfo", "%s\n\n%d Dateien, %s Bytes\n%d Ordner\n\n"
              "Datenträger: %s Bytes frei von %s", p->path, nf, a, nd, b, c);
}

static void
editors_dialog (void)
{
    form_field f[] = {
        { F_LABEL, 0, 0, "Leer = eingebauter Betrachter/Editor. !.! = Dateiname", NULL, 0, NULL, 0, 0 },
        { F_INPUT, 2, 0, "&Betrachter:", cfg.ext_viewer, sizeof (cfg.ext_viewer), NULL, 0, 44 },
        { F_INPUT, 3, 0, "&Editor:", cfg.ext_editor, sizeof (cfg.ext_editor), NULL, 0, 44 },
        { F_LABEL, 5, 0, "Pro Endung: NCN.EXT, z. B. \"F3 exe dll: hiew !.!\"", NULL, 0, NULL, 0, 0 },
        { F_BUTTON, 7, 16, "&OK", NULL, 0, NULL, 0, 0 },
        { F_BUTTON, 7, 26, "&Abbruch", NULL, 0, NULL, 0, 0 },
    };
    ncn_config save = cfg;

    if (form_run ("Editoren", 12, 64, f, 6, 0) == 4)
        config_save ();
    else
        cfg = save;
}

static void
do_view (int edit)
{
    fentry *e = panel_current (act ());
    char path[NCN_PATH], cmd[300];
    const char *ext_cmd = edit ? cfg.ext_editor : cfg.ext_viewer;

    if (e == NULL)
        return;
    if (e->attr & A_DIR)
    {
        if (!edit)
            panel_key (act (), K_ENTER);
        return;
    }
    if (path_join (path, act ()->path, e->name) != 0)
    {
        msg_error ("Fehler", "Der Pfad ist zu lang:\n%s", e->name);
        return;
    }
    if (ext_lookup (e->name, edit ? "F4" : "F3", cmd, sizeof (cmd)))
        run_on_file (cmd, path, edit);
    else if (ext_cmd[0] != '\0')
        run_on_file (ext_cmd, path, edit);
    else if (is_program_file (e->name) && cfg.auto_hexview)
        hiew_view (path, edit, -1, 0, NULL);     /* Option: Programme direkt in die HexView */
    else if (edit && is_program_file (e->name))
    {
        /* Programm mit dem Texteditor bearbeiten ist selten gewollt: fragen */
        char q[NCN_NAMELEN + 64];
        int r;

        snprintf (q, sizeof (q), "%s ist ein Programm.\nWomit bearbeiten?", e->name);
        r = msg_box ("Edit", q, "&HexView|&Texteditor|&Abbruch", 0);
        if (r == 0)
            hiew_view (path, 1, -1, 0, NULL);
        else if (r == 1)
            edit_file (path);
    }
    else if (edit)
        edit_file (path);
    else
        view_file (path, 0);
    reread_both ();
}

static void
edit_named (void)
{
    char name[NCN_NAMELEN] = "", path[NCN_PATH];

    if (!input_box ("Edit", "Datei bearbeiten (neu oder vorhanden):", name, sizeof (name), 0) || name[0] == '\0')
        return;
    if (vfs_is_net (name) || (isalpha ((unsigned char) name[0]) && name[1] == ':'))
        snprintf (path, sizeof (path), "%s", name);
    else if (path_join (path, act ()->path, name) != 0)
    {
        msg_error ("Fehler", "Der Pfad ist zu lang.");
        return;
    }
    path_normalize (path);      /* "..\\x.txt" auflösen; die Dateisysteme nehmen nur fertige Pfade */
    edit_file (path);
    panel_read (act (), path_base (path));
}

static void
view_named (void)
{
    char name[NCN_NAMELEN] = "", path[NCN_PATH];

    if (!input_box ("View", "Datei ansehen:", name, sizeof (name), 0) || name[0] == '\0')
        return;
    if (vfs_is_net (name) || (isalpha ((unsigned char) name[0]) && name[1] == ':'))
        snprintf (path, sizeof (path), "%s", name);
    else if (path_join (path, act ()->path, name) != 0)
    {
        msg_error ("Fehler", "Der Pfad ist zu lang.");
        return;
    }
    path_normalize (path);
    view_file (path, 0);
}

static void
set_mode (panel *p, int mode)
{
    panel *o = (p == &pnl[0]) ? &pnl[1] : &pnl[0];
    int was_on = p->on, was_tree = p->mode == PM_TREE;

    if (p->mode == mode && (mode == PM_INFO || mode == PM_QUICK || mode == PM_TREE))
        p->mode = PM_BRIEF;
    else
        p->mode = mode;
    p->on = 1;
    /* Der Baum steuert das andere Panel; zwei Bäume hätten nichts zu steuern */
    if (p->mode == PM_TREE && o->mode == PM_TREE)
    {
        o->mode = PM_BRIEF;
        panel_read (o, NULL);
    }
    /* Info und Quick view zeigen das andere Panel; zwei davon zeigten nichts */
    if ((p->mode == PM_INFO || p->mode == PM_QUICK) && (o->mode == PM_INFO || o->mode == PM_QUICK))
        o->mode = PM_BRIEF;
    if (!was_on || (was_tree && p->mode != PM_TREE))
        panel_read (p, NULL);       /* ausgeschaltete Panels und Bäume haben keine Liste */
}

/* Dateibefehl im Tree-Panel. F7 legt im Ordner unter dem Baum-Cursor einen
 * Ordner an. Die anderen Befehle gelten diesem Ordner selbst: Für ihre Dauer
 * trägt das Panel eine Liste mit genau diesem einen Eintrag in seinem
 * Elternordner, damit Kopieren, Verschieben, Löschen, Attribute und Packen
 * arbeiten wie in einer Dateiliste. */
static void
tree_cmd (int c)
{
    panel *p = act ();
    char sel[NCN_PATH], parent[NCN_PATH], root[NCN_PATH], name[NCN_NAMELEN];
    fentry *one, st;

    if (c == CMD_MKDIR)
    {
        op_mkdir ();
        panel_invalidate_cache ();
        return;
    }
    snprintf (sel, sizeof (sel), "%s", p->path);
    snprintf (parent, sizeof (parent), "%s", p->path);
    tree_root_of (sel, root);
    if (str_icmp (sel, root) == 0 || !path_parent (parent, name) || name[0] == '\0')
    {
        msg_info ("Baum", "Das oberste Verzeichnis lässt sich nicht kopieren,\n"
                  "verschieben, löschen oder packen.");
        return;
    }
    one = calloc (1, sizeof (fentry));
    if (one == NULL || vfs_for (sel)->stat (sel, one) != 0 || !(one->attr & A_DIR))
    {
        msg_error ("Baum", "%s\n%s", sel, one == NULL ? tr ("Zu wenig Speicher") : tr ("Der Ordner ist nicht mehr da."));
        free (one);
        tree_invalidate ();     /* Baum neu lesen */
        return;
    }
    snprintf (one->name, sizeof (one->name), "%s", name);
    one->marked = 0;
    free (p->e);
    snprintf (p->path, sizeof (p->path), "%s", parent);
    p->e = one;
    p->n = 1;
    p->cur = p->top = 0;
    p->nmarked = 0;
    p->msize = 0;
    tree_busy = 1;
    switch (c)
    {
    case CMD_COPY: op_copy_move (0); break;
    case CMD_MOVE: op_copy_move (1); break;
    case CMD_DELETE: op_delete (); break;
    case CMD_ATTRIB: op_attrib (); break;
    case CMD_PACK: op_pack (); break;
    }
    tree_busy = 0;
    free (p->e);
    p->e = NULL;
    p->n = 0;
    p->nmarked = 0;
    /* Gibt es den Ordner noch, bleibt der Cursor auf ihm; sonst (gelöscht,
     * verschoben, umbenannt) steht er auf dem Elternordner */
    if (vfs_for (sel)->stat (sel, &st) == 0 && (st.attr & A_DIR))
        snprintf (p->path, sizeof (p->path), "%s", sel);
    panel_invalidate_cache ();
}

static void
do_cmd (int cmd)
{
    panel *p = (cmd & CMD_RIGHT) ? &pnl[1] : &pnl[0];
    int c = cmd & ~CMD_RIGHT;

    if (c >= CMD_TOOL_BASE && c < CMD_TOOL_BASE + 32)
    {
        run_menu_command (tool_cmds[c - CMD_TOOL_BASE]);
        return;
    }
    /* Im Tree-Panel gelten die Dateibefehle dem Ordner unter dem Baum-Cursor */
    if (tree_active (act ()) && (c == CMD_COPY || c == CMD_MOVE || c == CMD_MKDIR || c == CMD_DELETE
                                 || c == CMD_PACK || c == CMD_ATTRIB))
    {
        tree_cmd (c);
        return;
    }
    /* Was auf die Datei unter dem Cursor oder auf die Markierungen wirkt, gibt
     * es nur, wenn der Benutzer die Liste sieht (nicht bei Strg-O, einem
     * ausgeschalteten oder einem Info-Panel). */
    switch (c)
    {
    case CMD_VIEW: case CMD_EDIT: case CMD_COPY: case CMD_MOVE: case CMD_MKDIR: case CMD_DELETE:
    case CMD_PACK: case CMD_ATTRIB: case CMD_SELECT: case CMD_DESELECT: case CMD_INVERT: case CMD_RESTORE:
    case CMD_FIND: case CMD_FINDPANEL: case CMD_COMPARE:
        if (!panel_usable (act ()) || (c == CMD_COMPARE && !panel_usable (other ())))
            return;
        break;
    }
    switch (c)
    {
    case CMD_COPY: case CMD_MOVE: case CMD_DELETE: case CMD_ATTRIB:
        /* Diese Operationen nehmen die Markierung erledigter Dateien weg:
         * vorher merken, damit "Re-store selection" sie zurückholen kann */
        if (act ()->nmarked > 0)
            panel_save_selection (act ());
        break;
    }
    switch (c)
    {
    case CMD_BRIEF: set_mode (p, PM_BRIEF); break;
    case CMD_FULL: set_mode (p, PM_FULL); break;
    case CMD_WIDE: set_mode (p, PM_WIDE); break;
    case CMD_INFO: set_mode (p, PM_INFO); break;
    case CMD_TREE: set_mode (p, PM_TREE); break;
    case CMD_QUICKVIEW: set_mode (p, PM_QUICK); break;
    case CMD_FINDPANEL: op_find (); break;
    case CMD_DIRINFO: dir_info (); break;
    case CMD_ONOFF:
        p->on = !p->on;
        if (p->on)
            panel_read (p, NULL);       /* ausgeschaltete Panels werden nicht mitgelesen */
        break;
    case CMD_SORT_NAME: p->sort = PS_NAME; panel_sort (p); break;
    case CMD_SORT_EXT: p->sort = PS_EXT; panel_sort (p); break;
    case CMD_SORT_TIME: p->sort = PS_TIME; panel_sort (p); break;
    case CMD_SORT_SIZE: p->sort = PS_SIZE; panel_sort (p); break;
    case CMD_SORT_UNSORTED: p->sort = PS_UNSORTED; panel_read (p, NULL); break;
    case CMD_REREAD:
        if (p->mode == PM_TREE)
            tree_invalidate ();
        panel_read (p, NULL);
        break;
    case CMD_FILTER: filter_dialog (p); break;
    case CMD_DRIVE:
        if (drive_menu (p == &pnl[1]))
            active = (p == &pnl[1]);
        break;
    case CMD_HELP: help_screen (); break;
    case CMD_USERMENU: user_menu (); break;
    case CMD_VIEW: do_view (0); break;
    case CMD_EDIT: do_view (1); break;
    case CMD_COPY: op_copy_move (0); panel_invalidate_cache (); break;
    case CMD_MOVE: op_copy_move (1); panel_invalidate_cache (); break;
    case CMD_MKDIR: op_mkdir (); panel_invalidate_cache (); break;
    case CMD_DELETE: op_delete (); panel_invalidate_cache (); break;
    case CMD_PACK: op_pack (); panel_invalidate_cache (); break;
    case CMD_ATTRIB: op_attrib (); panel_invalidate_cache (); break;
    case CMD_SELECT: select_dialog (1); break;
    case CMD_DESELECT: select_dialog (0); break;
    case CMD_INVERT: panel_invert (act ()); break;
    case CMD_RESTORE: panel_restore_selection (act ()); break;
    case CMD_QUIT:
        {
            char q[96];

            snprintf (q, sizeof (q), "Wollen Sie %s beenden?", NCN_NAME);
            if (!cfg.confirm_quit || msg_box (NCN_NAME, q, "&Ja|&Nein", 0) == 0)
                quit_now = 1;
        }
        break;
    case CMD_NCD:
        {
            panel *a = act ();
            char np[NCN_PATH];

            snprintf (np, sizeof (np), "%s", a->path);
            if (ncd_tree (np))
            {
                if (a->mode == PM_TREE)
                    snprintf (a->path, sizeof (a->path), "%s", np);    /* tree_sync zieht nach */
                else if (panel_chdir (a, np) != 0)
                    msg_error ("NCD-Baum", "%s\n%s", np, vfs_error ());
            }
        }
        break;
    case CMD_FIND: op_find (); break;
    case CMD_HISTORY: history_list (); break;
    case CMD_SYSINFO: sysinfo_show (); break;
    case CMD_SWAP: swap_panels (); break;
    case CMD_PANELS: panels_visible = !panels_visible; break;
    case CMD_COMPARE: compare_dirs (); break;
    case CMD_MENUEDIT:
        {
            char path[NCN_PATH];

            if (path_join (path, ncn_dir, "NCN.MNU") == 0)
                edit_file (path);
        }
        break;
    case CMD_EXTEDIT:
        {
            char path[NCN_PATH];

            if (path_join (path, ncn_dir, "NCN.EXT") == 0)
                edit_file (path);
        }
        break;
    case CMD_EDITORS: editors_dialog (); break;
    case CMD_CONFIG: config_dialog (); break;
    }
}

/* ------------------------------------------------------------------ Schnellsuche */

static int
quick_search (int first)
{
    char pat[64];
    int len = 0, key = 0;
    panel *p = act ();
    int row = panel_top_row () + panel_height () - 1;

    pat[0] = (char) first;
    pat[1] = '\0';
    len = 1;
    panel_find_prefix (p, pat, p->cur);
    for (;;)
    {
        redraw_all ();
        scr_fill (row, p->left + 2, 1, 30, C_DLG, ' ');
        scr_puts (row, p->left + 3, C_DLG, tr ("Suche:"));
        scr_puts (row, p->left + 10, C_DLG_INPUT, pat);
        scr_cursor (row, p->left + 10 + len);
        scr_flush ();
        key = kbd_get ();
        if (key & 0x0400)
            key &= 0xFF;     /* weiter mit Alt gedrückt */
        if (key == K_BS)
        {
            if (len > 0)
                pat[--len] = '\0';
            if (len == 0)
                return 0;
            panel_find_prefix (p, pat, 0);
            continue;
        }
        if (key > ' ' && key < 256 && len < 60)
        {
            pat[len++] = (char) key;
            pat[len] = '\0';
            if (!panel_find_prefix (p, pat, p->cur))
                pat[--len] = '\0';
            continue;
        }
        if (key == K_ESC)
            return 0;
        return key;      /* andere Taste: Suche beenden und Taste verarbeiten */
    }
}

/* ------------------------------------------------------------------ Hauptschleife */

/* Menü m öffnen (F9, Klick in die oberste Zeile) und den gewählten Befehl ausführen */
static void
open_menu (int m)
{
    int cmd = menu_run (m);

    if (cmd != 0)
    {
        /* nächstes Mal wieder dieses Menü öffnen */
        if ((cmd & ~CMD_RIGHT) <= CMD_DRIVE)
            last_menu = (cmd & CMD_RIGHT) ? 4 : 0;
        else if ((cmd & ~CMD_RIGHT) <= CMD_QUIT)
            last_menu = 1;
        else if ((cmd & ~CMD_RIGHT) < CMD_TOOL_BASE)
            last_menu = 2;
        else
            last_menu = 3;
        do_cmd (cmd);
    }
}

/* Mausklick im Hauptbild */
static int handle_key (int key);

static int
mouse_main (void)
{
    int k;

    if (mouse.row == scr_rows - 1)
    {
        /* Funktionstastenleiste: wie die Taste, auch mit Alt/Strg/Shift */
        int sh = kbd_shift () & 0x0F, w = scr_cols / 10;

        if (mouse.button != 1 || mouse.event == ME_DRAG)
            return 1;
        k = mouse.col / (w > 0 ? w : 1);
        if (k > 9)
            k = 9;
        return handle_key ((sh & 0x08) ? K_AF (k + 1) : (sh & 0x04) ? K_CF (k + 1) : (sh & 0x03) ? K_SF (k + 1)
                           : K_F (k + 1));
    }
    if (mouse.row == 0 && mouse.button == 1 && mouse.event != ME_DRAG)
    {
        /* oberste Zeile: das Menü, dessen Titel dort erscheint */
        k = menu_at (mouse.col);
        open_menu (k >= 0 ? k : last_menu);
        return 1;
    }
    if (!panels_visible)
        return 1;
    for (k = 0; k < 2; k++)
        if (panel_contains (&pnl[k], mouse.row, mouse.col))
        {
            panel *p = &pnl[k];

            if (k != active)
            {
                if (!is_list_panel (p))
                    return 1;   /* Info, Quick view: nichts zu wählen */
                active = k;
            }
            if (panel_mouse (p) == 2 && !panel_key (p, K_ENTER))
                enter_on_file ();
            return 1;
        }
    return 1;
}

static int
handle_key (int key)
{
    panel *p = act ();
    int len = (int) strlen (cmdline);

    if (key == K_MOUSE)
        return mouse_main ();
    /* Retro-DOS: Der Pi 400 hat keinen Ziffernblock. Kein Befehl beginnt mit
     * diesen Zeichen, also dürfen es auch die normalen Tasten sein */
    if (len == 0 && key == '+')
        key = K_GPLUS;
    if (len == 0 && key == '-')
        key = K_GMINUS;
    if (len == 0 && key == '*')
        key = K_GSTAR;
    switch (key)
    {
    case K_F (1): do_cmd (CMD_HELP); return 1;
    case K_F (2): do_cmd (CMD_USERMENU); return 1;
    case K_F (3): do_cmd (CMD_VIEW); return 1;
    case K_F (4): do_cmd (CMD_EDIT); return 1;
    case K_F (5): do_cmd (CMD_COPY); return 1;
    case K_F (6): do_cmd (CMD_MOVE); return 1;
    case K_F (7): do_cmd (CMD_MKDIR); return 1;
    case K_F (8): do_cmd (CMD_DELETE); return 1;
    case K_F (9): open_menu (last_menu); return 1;
    case K_F (10): do_cmd (CMD_QUIT); return 1;
    case K_AF (1): do_cmd (CMD_DRIVE); return 1;
    case K_AF (2): do_cmd (CMD_DRIVE | CMD_RIGHT); return 1;
    case K_AF (3): view_named (); return 1;
    case K_AF (4): edit_named (); return 1;
    case K_AF (5): do_cmd (CMD_PACK); return 1;
    case K_AF (7): do_cmd (CMD_FIND); return 1;
    case K_AF (8): do_cmd (CMD_HISTORY); return 1;
    case K_AF (10): do_cmd (CMD_NCD); return 1;
    case K_CF (1): do_cmd (CMD_ONOFF); return 1;
    case K_CF (2): do_cmd (CMD_ONOFF | CMD_RIGHT); return 1;
    case K_CF (3): do_cmd (CMD_SORT_NAME | (active ? CMD_RIGHT : 0)); return 1;
    case K_CF (4): do_cmd (CMD_SORT_EXT | (active ? CMD_RIGHT : 0)); return 1;
    case K_CF (5): do_cmd (CMD_SORT_TIME | (active ? CMD_RIGHT : 0)); return 1;
    case K_CF (6): do_cmd (CMD_SORT_SIZE | (active ? CMD_RIGHT : 0)); return 1;
    case K_CF (7): do_cmd (CMD_SORT_UNSORTED | (active ? CMD_RIGHT : 0)); return 1;
    case K_SF (9): do_cmd (CMD_CONFIG); return 1;
    case K_TAB:
        if (is_list_panel (other ()))
            active = 1 - active;
        return 1;
    case K_CTRL ('o'): do_cmd (CMD_PANELS); return 1;
    case K_CTRL ('u'): do_cmd (CMD_SWAP); return 1;
    case K_CTRL ('l'): do_cmd (CMD_INFO | (active ? 0 : CMD_RIGHT)); return 1;
    case K_CTRL ('q'): do_cmd (CMD_QUICKVIEW | (active ? 0 : CMD_RIGHT)); return 1;
    case K_CTRL ('e'):
        if (nhistory > 0)
        {
            hist_pos = hist_pos + 1 < nhistory ? hist_pos + 1 : nhistory - 1;
            snprintf (cmdline, sizeof (cmdline), "%s", history[hist_pos]);
            cmdpos = (int) strlen (cmdline);
        }
        return 1;
    case K_CTRL ('x'):
        if (hist_pos > 0)
        {
            hist_pos--;
            snprintf (cmdline, sizeof (cmdline), "%s", history[hist_pos]);
        }
        else
        {
            hist_pos = -1;
            cmdline[0] = '\0';
        }
        cmdpos = (int) strlen (cmdline);
        return 1;
    case K_CENTER:      /* Strg-Enter = Strg-J */
        {
            fentry *e = panel_current (p);

            if (panel_usable (p) && e != NULL && strcmp (e->name, "..") != 0
                && len + (int) strlen (e->name) + 2 < (int) sizeof (cmdline))
            {
                char ins[NCN_NAMELEN + 2], full[NCN_PATH], dpath[NCN_PATH];
                const char *name = e->name;

                /* Die Befehlszeile geht an DOS: lokale Dateien mit langem
                 * Namen unter ihrem kurzen einfügen */
                if (!vfs_is_net (p->path) && path_join (full, p->path, e->name) == 0
                    && vfs_dos_path (full, dpath) == 0)
                    name = path_base (dpath);
                snprintf (ins, sizeof (ins), "%s ", name);
                memmove (cmdline + cmdpos + strlen (ins), cmdline + cmdpos, (size_t) (len - cmdpos + 1));
                memcpy (cmdline + cmdpos, ins, strlen (ins));
                cmdpos += (int) strlen (ins);
            }
        }
        return 1;
    case K_GPLUS:
        if (len == 0)
        {
            do_cmd (CMD_SELECT);
            return 1;
        }
        key = '+';
        break;
    case K_GMINUS:
        if (len == 0)
        {
            do_cmd (CMD_DESELECT);
            return 1;
        }
        key = '-';
        break;
    case K_GSTAR:
        if (len == 0)
        {
            do_cmd (CMD_INVERT);
            return 1;
        }
        key = '*';
        break;
    case K_ESC:
        cmdline[0] = '\0';
        cmdpos = 0;
        return 1;
    }

    /* Befehlszeile mit Text: Bearbeitungstasten */
    if (len > 0)
    {
        switch (key)
        {
        case K_ENTER: exec_cmdline (); return 1;
        case K_LEFT: if (cmdpos > 0) cmdpos--; return 1;
        case K_RIGHT: if (cmdpos < len) cmdpos++; return 1;
        case K_HOME: cmdpos = 0; return 1;
        case K_END: cmdpos = len; return 1;
        case K_DEL:
            if (cmdpos < len)
                memmove (cmdline + cmdpos, cmdline + cmdpos + 1, (size_t) (len - cmdpos));
            return 1;
        }
    }
    if (key == K_BS)
    {
        if (cmdpos > 0)
        {
            memmove (cmdline + cmdpos - 1, cmdline + cmdpos, (size_t) (len - cmdpos + 1));
            cmdpos--;
        }
        return 1;
    }

    if ((key & 0x0400) && !(key & K_EXT))
    {
        int k;

        if (!panel_usable (p) && !tree_active (p))
            return 1;           /* Schnellsuche nur in einer sichtbaren Liste oder im Baum */
        k = quick_search (key & 0xFF);

        if (k != 0)
            return handle_key (k);
        return 1;
    }

    if (tree_active (p) && tree_panel_key (p, key))
        return 1;
    if (panel_usable (p) && panel_key (p, key))
        return 1;
    if (key == K_ENTER)
    {
        enter_on_file ();
        return 1;
    }
    if (key >= ' ' && key < 256)
    {
        if (len + 1 < (int) sizeof (cmdline))
        {
            memmove (cmdline + cmdpos + 1, cmdline + cmdpos, (size_t) (len - cmdpos + 1));
            cmdline[cmdpos++] = (char) key;
        }
        return 1;
    }
    return 0;
}

/* Ordner für NCN.INI: Netzpfade nicht (bräuchten beim Start ein Kennwort),
 * aus einem Archiv der Ordner, in dem es liegt */
static void
saved_path (char *out, size_t size, const char *path)
{
    char tmp[NCN_PATH];

    snprintf (tmp, sizeof (tmp), "%s", path);
    while (vfs_is_arc (tmp))
    {
        size_t n = strlen (tmp);

        if (strcmp (tmp + n - 2, "::") == 0)
            tmp[n - 2] = '\0';         /* Wurzel des Archivs -> die Archivdatei */
        if (!path_parent (tmp, NULL))
            break;
    }
    snprintf (out, size, "%s", vfs_outside_dos (tmp) ? "" : tmp);
}

static void
start_dir (char *out, const char *saved)
{
    if (saved[0] != '\0' && !vfs_is_net (saved))
    {
        fentry st;

        if (vfs_local.stat (saved, &st) == 0 && (st.attr & A_DIR))
        {
            snprintf (out, NCN_PATH, "%s", saved);
            return;
        }
    }
    if (getcwd (out, NCN_PATH) == NULL)
        strcpy (out, "A:\\");
    path_normalize (out);
    vfs_long_path (out);
}

/* Startordner von der Befehlszeile. Die Panels arbeiten nur mit vollständigen
 * Pfaden; relative Angaben (".", "..\x", "\dos", "d:x") gelten ab dem
 * aktuellen Verzeichnis beim Start und werden hier ergänzt. */
static void
start_arg (panel *p, const char *arg)
{
    char full[NCN_PATH];

    /* _fixpath prüft keine Längen: nur, was sicher in den Puffer passt */
    if (!vfs_is_net (arg) && !path_is_abs (arg) && strlen (arg) < 128)
    {
        _fixpath (arg, full);
        arg = full;
    }
    panel_go (p, arg);
}

int
main (int argc, char **argv)
{
    char lp[NCN_PATH], rp[NCN_PATH];

    snprintf (ncn_dir, sizeof (ncn_dir), "%s", argv[0]);
    {
        char *s = strrchr (ncn_dir, '/'), *b = strrchr (ncn_dir, '\\');

        if (b > s)
            s = b;
        if (s != NULL)
            *s = '\0';
        else if (getcwd (ncn_dir, sizeof (ncn_dir)) == NULL)
            strcpy (ncn_dir, ".");
    }
    path_normalize (ncn_dir);

    cp_init ();
    config_load ();
    ncn_lang_init (cfg.language);
    /* Auch wenn das Programm mittendrin mit exit() endet (kein Speicher), soll
     * der DOS-Bildschirm zurückkommen; scr_done verträgt den zweiten Aufruf. */
    atexit (scr_done);
    scr_init ();

    start_dir (lp, cfg.left_path);
    start_dir (rp, cfg.right_path);
    panel_init (&pnl[0], lp);
    panel_init (&pnl[1], rp);
    pnl[0].mode = cfg.left_mode == PM_TREE ? PM_BRIEF : cfg.left_mode;
    pnl[1].mode = cfg.right_mode == PM_TREE ? PM_BRIEF : cfg.right_mode;
    pnl[0].sort = cfg.left_sort;
    pnl[1].sort = cfg.right_sort;
    panel_layout ();
    if (panel_read (&pnl[0], NULL) != 0)
    {
        panel_init (&pnl[0], "A:\\");
        panel_read (&pnl[0], NULL);
    }
    if (panel_read (&pnl[1], NULL) != 0)
    {
        panel_init (&pnl[1], "A:\\");
        panel_read (&pnl[1], NULL);
    }

    /* NCN [links [rechts]]: Startordner, auch //benutzer:kennwort@server/freigabe */
    if (argc > 1)
        start_arg (&pnl[0], argv[1]);
    if (argc > 2)
        start_arg (&pnl[1], argv[2]);

    while (!quit_now)
    {
        int key;

        const char *hint;

        fix_active ();
        redraw_all ();
        scr_flush ();
        /* Konnte ein langer Dateiname nicht eingetragen werden, steht die
         * Datei unter ihrem kurzen Namen da. Das soll niemanden überraschen. */
        hint = vfs_local_note ();
        if (hint[0] != '\0')
        {
            msg_info ("Lange Dateinamen", "%s\nDer Eintrag hat nur seinen kurzen Namen bekommen.", hint);
            continue;
        }
        key = wait_key ();
        handle_key (key);
    }

    /* Zustand merken; Netzpfade nicht (die bräuchten beim Start ein Kennwort) */
    saved_path (cfg.left_path, sizeof (cfg.left_path), pnl[0].path);
    saved_path (cfg.right_path, sizeof (cfg.right_path), pnl[1].path);
    cfg.left_mode = pnl[0].mode;
    cfg.right_mode = pnl[1].mode;
    cfg.left_sort = pnl[0].sort;
    cfg.right_sort = pnl[1].sort;
    config_save ();
    chdir_local (act ()->path);
    scr_done ();
    return 0;
}
