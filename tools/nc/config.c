/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/* Für Retro-DOS geändert (Dezember 2026), siehe README.md */
/*
 * Einstellungen in NCN.INI im Programmordner (Text, Abschnitte nur zur
 * Übersicht; Schlüssel sind eindeutig).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

ncn_config cfg;
char ncn_dir[NCN_PATH];

static void
defaults (void)
{
    memset (&cfg, 0, sizeof (cfg));
    strcpy (cfg.ip, "dhcp");
    cfg.sign = 1;
    cfg.netbios = 1;
    cfg.lfn = 1;
    cfg.mouse = 1;
    cfg.ftp_tls = 1;
    cfg.version = 0;
    snprintf (cfg.timezone, sizeof (cfg.timezone), "%s", tz_zones[0].tz);    /* Deutschland */
    cfg.lines = 30;
    cfg.icons = 1;
    cfg.show_hidden = 0;        /* Retro-DOS: wie bei DIR */
    cfg.lowercase = 1;
    cfg.confirm_delete = 1;
    cfg.confirm_overwrite = 1;
    cfg.confirm_quit = 1;
    cfg.left_mode = PM_BRIEF;
    cfg.right_mode = PM_BRIEF;
    cfg.left_sort = PS_NAME;
    cfg.right_sort = PS_NAME;
}

static int
ini_path (char *out)
{
    return path_join (out, ncn_dir, "NCN.INI");
}

/* Werte aus der Datei auf das begrenzen, was der Rest des Programms kennt.
 * Eine von Hand geänderte oder beschädigte NCN.INI darf nicht zum Absturz
 * führen (ein unbekannter Panelmodus teilte beim Zeichnen durch null). */
static void
sanitize (void)
{
    int *const flags[] = { &cfg.sign, &cfg.netbios, &cfg.show_hidden, &cfg.lowercase, &cfg.ftp_tls, &cfg.ftp_active,
                           &cfg.auto_hexview, &cfg.mouse, &cfg.confirm_delete, &cfg.confirm_overwrite,
                           &cfg.confirm_quit };
    int *const modes[] = { &cfg.left_mode, &cfg.right_mode };
    int *const sorts[] = { &cfg.left_sort, &cfg.right_sort };
    size_t i;

    for (i = 0; i < sizeof (flags) / sizeof (flags[0]); i++)
        *flags[i] = *flags[i] != 0;
    /* Info und Quick view zeigen das andere Panel und gelten nur für die
     * Sitzung; gestartet wird immer mit Dateilisten */
    for (i = 0; i < 2; i++)
        if (*modes[i] != PM_BRIEF && *modes[i] != PM_FULL && *modes[i] != PM_WIDE)
            *modes[i] = PM_BRIEF;
    for (i = 0; i < 2; i++)
        if (*sorts[i] < PS_NAME || *sorts[i] > PS_UNSORTED)
            *sorts[i] = PS_NAME;
    if (cfg.version < 0 || cfg.version > 3)
        cfg.version = 0;
    cfg.lines = 30;             /* Retro-DOS: immer 30 Zeilen */
    if (cfg.video != 800 && cfg.video != 1024 && cfg.video != 1280)
        cfg.video = 0;
    if (cfg.lfn < 0 || cfg.lfn > 2)
        cfg.lfn = 1;
    if (cfg.ftp_tls12 < 0 || cfg.ftp_tls12 > 2)
        cfg.ftp_tls12 = 0;
}

static void
set_str (char *dst, size_t size, const char *v)
{
    snprintf (dst, size, "%s", v);
}

#define STR(k, field) { k, cfg.field, sizeof (cfg.field), NULL }
#define INT(k, field) { k, NULL, 0, &cfg.field }

static const struct
{
    const char *key;
    char *s;
    size_t size;
    int *i;
} keys[] = {
    STR ("ip", ip), STR ("netmask", netmask), STR ("gateway", gateway), STR ("dns", dns),
    STR ("domain", domain), STR ("user", user), INT ("sign", sign), INT ("version", version),
    INT ("netbios", netbios), STR ("wins", wins),
    STR ("timezone", timezone),
    INT ("lines", lines), INT ("video", video), INT ("icons", icons), INT ("menubar", menubar), INT ("show_hidden", show_hidden), INT ("lowercase", lowercase),
    INT ("auto_hexview", auto_hexview), INT ("lfn", lfn), INT ("mouse", mouse),
    INT ("ftp_tls", ftp_tls), INT ("ftp_active", ftp_active), INT ("ftp_tls12", ftp_tls12),
    INT ("confirm_delete", confirm_delete), INT ("confirm_overwrite", confirm_overwrite),
    INT ("confirm_quit", confirm_quit),
    STR ("editor", ext_editor), STR ("viewer", ext_viewer), STR ("language", language),
    STR ("left_path", left_path), STR ("right_path", right_path),
    INT ("left_mode", left_mode), INT ("right_mode", right_mode),
    INT ("left_sort", left_sort), INT ("right_sort", right_sort),
};
#define NKEYS ((int) (sizeof (keys) / sizeof (keys[0])))

void
config_load (void)
{
    char path[NCN_PATH], line[600];
    FILE *f;
    int i, rc;

    defaults ();
    if (ini_path (path) != 0)
        return;
    f = fopen (path, "r");
    if (f == NULL)
        return;
    while ((rc = read_line (f, line, sizeof (line))) != 0)
    {
        char *eq, *k, *v;

        if (rc < 0 || line[0] == ';' || line[0] == '[' || line[0] == '\0')
            continue;       /* rc < 0: überlange Zeile, ganz verwerfen */
        eq = strchr (line, '=');
        if (eq == NULL)
            continue;
        *eq = '\0';
        k = line;
        v = eq + 1;
        while (*k == ' ')
            k++;
        for (i = (int) strlen (k); i > 0 && k[i - 1] == ' '; i--)
            k[i - 1] = '\0';
        while (*v == ' ')
            v++;
        if (strncmp (k, "recent", 6) == 0)
        {
            int n = atoi (k + 6) - 1;

            if (n >= 0 && n < 8)
                set_str (cfg.recent[n], sizeof (cfg.recent[n]), v);
            continue;
        }
        for (i = 0; i < NKEYS; i++)
            if (strcmp (k, keys[i].key) == 0)
            {
                if (keys[i].s != NULL)
                    set_str (keys[i].s, keys[i].size, v);
                else
                    *keys[i].i = atoi (v);
                break;
            }
    }
    fclose (f);
    sanitize ();
}

void
config_save (void)
{
    char path[NCN_PATH];
    FILE *f;
    int i;

    if (ini_path (path) != 0)
        return;
    f = fopen (path, "w");
    if (f == NULL)
        return;
    fprintf (f, "; %s %s - Einstellungen\n", NCN_NAME, NCN_VERSION);
    for (i = 0; i < NKEYS; i++)
    {
        if (strcmp (keys[i].key, "ip") == 0)
            fputs ("[Netz]\n", f);
        else if (strcmp (keys[i].key, "lines") == 0)
        {
            int r;

            for (r = 0; r < 8; r++)
                if (cfg.recent[r][0] != '\0')
                    fprintf (f, "recent%d=%s\n", r + 1, cfg.recent[r]);
            fputs ("[Anzeige]\n", f);
        }
        else if (strcmp (keys[i].key, "editor") == 0)
            fputs ("[Editoren]\n", f);
        else if (strcmp (keys[i].key, "left_path") == 0)
            fputs ("[Panels]\n", f);
        if (keys[i].s != NULL)
            fprintf (f, "%s=%s\n", keys[i].key, keys[i].s);
        else
            fprintf (f, "%s=%d\n", keys[i].key, *keys[i].i);
    }
    fclose (f);
}

void
config_add_recent (const char *share)
{
    int i, j;
    char tmp[128];

    snprintf (tmp, sizeof (tmp), "%s", share);
    for (i = 0; i < 8; i++)
        if (str_icmp (cfg.recent[i], tmp) == 0)
            break;
    if (i == 0)
        return;              /* steht schon vorn */
    if (i == 8)
        i = 7;
    for (j = i; j > 0; j--)
        memcpy (cfg.recent[j], cfg.recent[j - 1], sizeof (cfg.recent[j]));
    snprintf (cfg.recent[0], sizeof (cfg.recent[0]), "%s", tmp);
    config_save ();
}
