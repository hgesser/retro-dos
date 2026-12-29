/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Laufwerk wählen, Systeminformation und Einstellungen. Aus net.c von NCN
 * 0.8, für Retro-DOS ohne Netzwerk, Maus und Bildschirmmodi.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bdos.h"
#include "codepage.h"
#include "ncn.h"

int
drive_menu (int which)
{
    panel *p = &pnl[which];
    const char *items[26];
    char labels[26][32], path[NCN_PATH];
    struct drive_info info;
    int kind[26], n = 0, d, sel = 0, choice;

    for (d = 1; d <= 26; d++)
        if (drive_exists (d))
        {
            if ((int64_t) bdos_call2 (0x36, (uint64_t) d, (uint64_t) &info) < 0)
                info.label[0] = '\0';
            snprintf (labels[n], sizeof (labels[n]), "%c:  %-14s", 'A' + d - 1, info.label);
            if (p->path[0] == 'A' + d - 1)
                sel = n;
            kind[n] = d;
            items[n] = labels[n];
            n++;
        }
    choice = list_box (which ? "Laufwerk rechts" : "Laufwerk links", items, n, sel);
    if (choice < 0)
        return 0;
    if (getcwd_drive (kind[choice], path, sizeof (path)) != 0)
        snprintf (path, sizeof (path), "%c:\\", 'A' + kind[choice] - 1);
    return panel_chdir (p, path) == 0;
}

void
sysinfo_show (void)
{
    char text[1200], a[24], b[24], root[4] = "?:\\";
    unsigned long long fr, total;
    int d, n;

    fmt_size (a, ncn_free_memory (), 20);
    n = snprintf (text, sizeof (text), "%s %s\n\n"
                  "Freier Speicher: %s Bytes\n"
                  "Bildschirm: %d x %d, Codepage %d\n",
                  NCN_NAME, NCN_VERSION, a, scr_cols, scr_rows, cp_active ());
    for (d = 1; d <= 26 && n < (int) sizeof (text) - 80; d++)
    {
        root[0] = (char) ('A' + d - 1);
        if (!drive_exists (d) || vfs_local.freespace (root, &fr, &total) != 0)
            continue;
        fmt_size (a, fr, 20);
        fmt_size (b, total, 20);
        n += snprintf (text + n, sizeof (text) - (size_t) n, "\n%c: %s Bytes frei von %s", root[0], a, b);
    }
    msg_box ("Systeminformation", text, "&OK", 0);
}

void
config_dialog (void)
{
    ncn_config save = cfg;
    int lang = ncn_lang;
    enum { I_OK = 13 };
    form_field f[] = {
        { F_LABEL, 0, 0, "Sprache:", NULL, 0, NULL, 0, 0 },
        { F_RADIO, 0, 13, "&Deutsch", NULL, 0, &lang, 0, 0 },
        { F_RADIO, 0, 28, "Engl&isch", NULL, 0, &lang, 1, 0 },
        { F_CHECK, 2, 0, "&Versteckte und System-Dateien anzeigen", NULL, 0, &cfg.show_hidden, 0, 0 },
        { F_CHECK, 3, 0, "Dateinamen &klein (8.3), Ordner groß", NULL, 0, &cfg.lowercase, 0, 0 },
        { F_CHECK, 4, 0, "Menüleiste mit U&hr", NULL, 0, &cfg.menubar, 0, 0 },
        { F_INPUT, 6, 0, "Betrach&ter:", cfg.ext_viewer, sizeof (cfg.ext_viewer), NULL, 0, 40 },
        { F_INPUT, 7, 0, "&Editor:", cfg.ext_editor, sizeof (cfg.ext_editor), NULL, 0, 40 },
        { F_LABEL, 8, 0, "leer = eingebaut, sonst z. B. EDIT !.!", NULL, 0, NULL, 0, 0 },
        { F_LABEL, 10, 0, "Rückfragen vor", NULL, 0, NULL, 0, 0 },
        { F_CHECK, 11, 0, "&Löschen", NULL, 0, &cfg.confirm_delete, 0, 0 },
        { F_CHECK, 11, 16, "Übe&rschreiben", NULL, 0, &cfg.confirm_overwrite, 0, 0 },
        { F_CHECK, 11, 38, "&Beenden", NULL, 0, &cfg.confirm_quit, 0, 0 },
        { F_BUTTON, 13, 16, "&OK", NULL, 0, NULL, 0, 0 },
        { F_BUTTON, 13, 26, "Abbru&ch", NULL, 0, NULL, 0, 0 },
    };

    if (form_run ("Konfiguration", 18, 64, f, 15, 0) != I_OK)
    {
        cfg = save;
        return;
    }
    if (lang != ncn_lang || cfg.language[0] != '\0')
        snprintf (cfg.language, sizeof (cfg.language), "%s", lang ? "en" : "de");
    ncn_lang = lang;
    config_save ();
    panel_layout ();            /* Menüleiste ein- oder ausgeschaltet */
    panel_read (&pnl[0], NULL);
    panel_read (&pnl[1], NULL);
}
