/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Hilfsfunktionen ohne DOS-Abhängigkeit: Pfade, Dateinamenmuster, Zahlen-
 * und Datumsformate, Zeichenketten. Dieser Teil wird auch auf dem Bausystem
 * übersetzt und getestet (tests/host).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ncn.h"

/* ------------------------------------------------------------------ Speicher */

static void
out_of_memory (void)
{
    fputs (tr ("Zu wenig Speicher\n"), stderr);
    exit (3);
}

char *
xstrdup (const char *s)
{
    char *p = strdup (s != NULL ? s : "");

    if (p == NULL)
        out_of_memory ();
    return p;
}

void *
xmalloc (size_t n)
{
    void *p = malloc (n != 0 ? n : 1);

    if (p == NULL)
        out_of_memory ();
    return p;
}

void *
xrealloc (void *old, size_t n)
{
    void *p = realloc (old, n != 0 ? n : 1);

    if (p == NULL)
        out_of_memory ();
    return p;
}

/* ------------------------------------------------------------------ Formate */

/* Größe mit Tausenderpunkten; passt sie nicht in width, dann ohne Punkte,
 * danach in K/M/G/T. out braucht mindestens 28 Bytes (2^64 mit Punkten). */
void
fmt_size (char *out, unsigned long long n, int width)
{
    static const char unit[] = " KMGT";
    char digits[32], tmp[48];
    int u = 0;

    for (;;)
    {
        int len, i, j = 0;

        snprintf (digits, sizeof (digits), "%llu", n);
        len = (int) strlen (digits);
        for (i = 0; i < len; i++)
        {
            if (i > 0 && (len - i) % 3 == 0)
                tmp[j++] = '.';
            tmp[j++] = digits[i];
        }
        if (u > 0)
            tmp[j++] = unit[u];
        tmp[j] = '\0';
        if (j <= width)
            break;
        if (u > 0)
            snprintf (tmp, sizeof (tmp), "%s%c", digits, unit[u]);
        else
            snprintf (tmp, sizeof (tmp), "%s", digits);
        if ((int) strlen (tmp) <= width || u == 4)
            break;
        n = n / 1024 + (n % 1024 >= 512);   /* runden, ohne dass n + 512 ueberlaeuft */
        u++;
    }
    strcpy (out, tmp);
}

void
fmt_date (char *out, time_t t)
{
    struct tm *tm = localtime (&t);

    if (tm == NULL)
        strcpy (out, "--.--.--");
    else
        snprintf (out, 9, "%02d.%02d.%02d", tm->tm_mday % 100, (tm->tm_mon + 1) % 100,
                  ((tm->tm_year % 100) + 100) % 100);
}

void
fmt_time (char *out, time_t t)
{
    struct tm *tm = localtime (&t);

    if (tm == NULL)
        strcpy (out, "--:--");
    else
        snprintf (out, 6, "%02d:%02d", tm->tm_hour % 100, tm->tm_min % 100);
}

/* ------------------------------------------------------------------ Zeichenketten */

/* Großbuchstabe, auch für die Umlaute der Codepages 437/850 */
static int
fold (int c)
{
    c &= 0xFF;
    if (c >= 'a' && c <= 'z')
        return c - 32;
    switch (c)
    {
    case 0x84: return 0x8E;   /* ä Ä */
    case 0x94: return 0x99;   /* ö Ö */
    case 0x81: return 0x9A;   /* ü Ü */
    case 0x87: return 0x80;   /* ç Ç */
    case 0x82: return 0x90;   /* é É */
    case 0x86: return 0x8F;   /* å Å */
    case 0x91: return 0x92;   /* æ Æ */
    case 0xA4: return 0xA5;   /* ñ Ñ */
    default: return c;
    }
}

int
str_icmp (const char *a, const char *b)
{
    for (; *a && fold (*a) == fold (*b); a++, b++)
        ;
    return fold (*a) - fold (*b);
}

int
str_nicmp (const char *a, const char *b, size_t n)
{
    for (; n > 0 && *a && fold (*a) == fold (*b); a++, b++, n--)
        ;
    return n == 0 ? 0 : fold (*a) - fold (*b);
}

void
str_upper (char *s)
{
    for (; *s; s++)
        *s = (char) fold (*s);
}

void
str_lower (char *s)
{
    for (; *s; s++)
    {
        int c = (unsigned char) *s;

        if (c >= 'A' && c <= 'Z')
            *s = (char) (c + 32);
        else
            switch (c)
            {
            case 0x8E: *s = (char) 0x84; break;
            case 0x99: *s = (char) 0x94; break;
            case 0x9A: *s = (char) 0x81; break;
            case 0x80: *s = (char) 0x87; break;
            case 0x90: *s = (char) 0x82; break;
            case 0x8F: *s = (char) 0x86; break;
            case 0x92: *s = (char) 0x91; break;
            case 0xA5: *s = (char) 0xA4; break;
            }
    }
}

/* ------------------------------------------------------------------ Muster */

/* DOS-Art: "*.*" passt auf alles, auch ohne Punkt; "name." und "name.*"
 * passen auch auf Namen ganz ohne Punkt. Groß/Klein egal.
 * Ohne Rekursion (ein Rücksprungpunkt für den letzten Stern genügt), damit
 * auch lange Namen und viele Sterne schnell bleiben. */
int
wildmatch (const char *pat, const char *name)
{
    const char *star = NULL, *star_name = NULL;
    int no_dot = strchr (name, '.') == NULL;

    if (strcmp (pat, "*.*") == 0 || strcmp (pat, "*") == 0)
        return 1;
    for (;;)
    {
        if (*pat == '*')
        {
            while (*pat == '*')
                pat++;
            if (*pat == '\0')
                return 1;
            star = pat;
            star_name = name;
            continue;
        }
        if (*name == '\0')
        {
            if (*pat == '\0')
                return 1;
            if (no_dot && (strcmp (pat, ".") == 0 || strcmp (pat, ".*") == 0))
                return 1;
        }
        else if (*pat == '?' || (*pat != '\0' && fold (*pat) == fold (*name)))
        {
            pat++;
            name++;
            continue;
        }
        /* passt nicht: der letzte Stern verbraucht ein Zeichen mehr */
        if (star == NULL || *star_name == '\0')
            return 0;
        pat = star;
        name = ++star_name;
    }
}

/* Liste wie "*.exe;*.com". Trenner sind nur ';' und ','; Leerzeichen um ein
 * Muster zaehlen nicht, Leerzeichen im Muster schon ("mein bericht*.doc"
 * darf nicht in zwei Muster zerfallen und fremde Dateien markieren). */
int
wildmatch_list (const char *list, const char *name)
{
    const char *p = list;

    while (*p != '\0')
    {
        char pat[128];
        size_t len;

        while (*p == ' ' || *p == ';' || *p == ',')
            p++;
        len = strcspn (p, ";,");
        if (len > 0)
        {
            size_t n = len < sizeof (pat) - 1 ? len : sizeof (pat) - 1;

            memcpy (pat, p, n);
            while (n > 0 && pat[n - 1] == ' ')
                n--;
            pat[n] = '\0';
            if (wildmatch (pat, name))
                return 1;
        }
        p += len;
    }
    return 0;
}

/* ------------------------------------------------------------------ Textdateien */

/* Eine Zeile lesen und CR/LF abschneiden. 1 = Zeile gelesen, 0 = Dateiende,
 * -1 = die Zeile war laenger als der Puffer. Der Rest ist dann ueberlesen und
 * der Aufrufer verwirft die Zeile: Sonst wuerde ihr Ende als eigene Zeile
 * gedeutet (in NCN.EXT oder NCN.MNU also als fremder Befehl). */
int
read_line (FILE *f, char *buf, int size)
{
    size_t len;

    if (size < 2 || fgets (buf, size, f) == NULL)
        return 0;
    len = strlen (buf);
    if (len == (size_t) size - 1 && buf[len - 1] != '\n')
    {
        int c, more = 0;

        while ((c = getc (f)) != EOF && c != '\n')
            if (c != '\r')
                more = 1;
        if (more)
        {
            buf[0] = '\0';
            return -1;
        }
    }
    buf[strcspn (buf, "\r\n")] = '\0';
    return 1;
}

/* ------------------------------------------------------------------ Pfade */

/* Länge von "ftp://", "ftpes://" oder "ftps://" am Anfang (Groß/Klein
 * egal), sonst 0 */
int
vfs_ftp_scheme (const char *path)
{
    static const char *const schemes[] = { "ftp://", "ftpes://", "ftps://" };
    size_t i;

    for (i = 0; i < sizeof (schemes) / sizeof (schemes[0]); i++)
    {
        size_t n = strlen (schemes[i]);

        if (str_nicmp (path, schemes[i], n) == 0)
            return (int) n;
    }
    return 0;
}

int
vfs_is_ftp (const char *path)
{
    return vfs_ftp_scheme (path) > 0;
}

/* Länge des Teils vor dem Servernamen: 2 für //server, 6 für ftp://server */
static size_t
net_prefix (const char *path)
{
    int n = vfs_ftp_scheme (path);

    if (n > 0)
        return (size_t) n;
    if ((path[0] == '/' && path[1] == '/') || (path[0] == '\\' && path[1] == '\\'))
        return 2;
    return 0;
}

int
vfs_is_net (const char *path)
{
    return net_prefix (path) > 0;
}

/* Die Liste der Freigaben eines Servers (//server): dort gibt es weder
 * Dateien noch Ordner anzulegen. FTP hat so eine Ebene nicht. */
int
vfs_is_share_list (const char *path)
{
    return vfs_is_net (path) && !vfs_is_ftp (path) && path_is_root (path);
}

/* Vollständiger Pfad? Lokal "X:\..." (auch "X:/..."), Netz "//server..."
 * bzw. "ftp://server..." */
int
path_is_abs (const char *path)
{
    size_t n = net_prefix (path);

    if (n > 0)
        return path[n] != '\0' && path[n] != '/' && path[n] != '\\';
    return isalpha ((unsigned char) path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/');
}

static int
is_sep (int c)
{
    return c == '/' || c == '\\';
}

/* dir und name verbinden. Passt das Ergebnis nicht in NCN_PATH, wird out zu
 * PATH_INVALID (kein Dateisystem nimmt das an) und -1 geliefert: Ein gekürzter
 * Pfad könnte sonst auf eine andere Datei zeigen. */
int
path_join (char *out, const char *dir, const char *name)
{
    size_t n = strlen (dir), m = strlen (name);
    int need_sep = !(n > 0 && is_sep (dir[n - 1]));
    char tmp[NCN_PATH];

    if (n + (size_t) need_sep + m >= NCN_PATH)
    {
        strcpy (out, PATH_INVALID);
        return -1;
    }
    memcpy (tmp, dir, n);
    if (need_sep)
        tmp[n++] = vfs_is_net (dir) ? '/' : '\\';
    memcpy (tmp + n, name, m + 1);
    memcpy (out, tmp, n + m + 1);       /* über tmp: out darf dir oder name sein */
    return 0;
}

/* Anzahl der Teile von //server/freigabe/...: 1 = Server, 2 = Freigabe usw.
 * (bei ftp://server/... ebenso; dort ist Server zugleich "/") */
static int
net_depth (const char *path)
{
    const char *p = path + net_prefix (path);
    int d = 0;

    while (*p)
    {
        while (is_sep (*p))
            p++;
        if (*p == '\0')
            break;
        d++;
        while (*p && !is_sep (*p))
            p++;
    }
    return d;
}

/* Oberste Ebene: "C:\", "//server" (Liste der Freigaben), "ftp://server" ("/") */
int
path_is_root (const char *path)
{
    if (vfs_is_net (path))
        return net_depth (path) <= 1;
    return strlen (path) <= 3;
}

const char *
path_base (const char *path)
{
    const char *a = strrchr (path, '\\'), *b = strrchr (path, '/'), *p = a > b ? a : b;

    if (p == NULL)
        return (path[0] != '\0' && path[1] == ':') ? path + 2 : path;
    return p + 1;
}

/* Letzten Teil abschneiden; child_out (NCN_NAMELEN Bytes oder NULL) bekommt
 * ihn. 0 = path ist schon die oberste Ebene. */
int
path_parent (char *path, char *child_out)
{
    char *p;
    char *a, *b;

    if (child_out != NULL)
        child_out[0] = '\0';
    if (path_is_root (path))
        return 0;
    a = strrchr (path, '\\');
    b = strrchr (path, '/');
    p = a > b ? a : b;
    if (p == NULL)
        return 0;
    if (child_out != NULL)
    {
        size_t n;

        snprintf (child_out, NCN_NAMELEN, "%s", p + 1);
        /* aus der Wurzel eines Archivs (C:\X.ZIP::): der Name der Archivdatei */
        n = strlen (child_out);
        if (n > 2 && child_out[n - 1] == ':' && child_out[n - 2] == ':')
            child_out[n - 2] = '\0';
    }
    if (!vfs_is_net (path) && p == path + 2)
        p[1] = '\0';        /* C:\ bleibt mit Backslash */
    else
        *p = '\0';
    return 1;
}

/* "." und ".." auflösen, doppelte Trenner entfernen, Trenner vereinheitlichen.
 * Lokal: C:\ORDNER\DATEI, Netz: //server/freigabe/ordner. Arbeitet im Puffer
 * path (NCN_PATH Bytes). Relative Pfade bleiben unverändert. ".." führt nie
 * über das Laufwerk bzw. den Server hinaus. */
void
path_normalize (char *path)
{
    size_t pre = net_prefix (path);
    int net = pre > 0, count = 0, min;
    char sep = net ? '/' : '\\';
    char *r, *w, *floor;

    if (net)
        path[pre - 2] = path[pre - 1] = '/';
    else
    {
        if (!(isalpha ((unsigned char) path[0]) && path[1] == ':'))
            return;
        path[0] = (char) toupper ((unsigned char) path[0]);
        if (!is_sep (path[2]))
        {
            /* "C:" oder "C:name": Trenner einfügen */
            size_t len = strlen (path);

            if (len + 2 > NCN_PATH)
            {
                strcpy (path, PATH_INVALID);
                return;
            }
            memmove (path + 3, path + 2, len - 1);
        }
        path[2] = '\\';
    }
    floor = path + (net ? pre : 3);     /* dahinter stehen die Teile */
    min = net ? 1 : 0;                  /* im Netz bleibt der Servername */
    r = w = floor;
    while (*r)
    {
        char *start;
        size_t len;

        while (is_sep (*r))
            r++;
        if (*r == '\0')
            break;
        start = r;
        while (*r && !is_sep (*r))
            r++;
        len = (size_t) (r - start);
        if (len == 1 && start[0] == '.')
            continue;
        if (len == 2 && start[0] == '.' && start[1] == '.')
        {
            if (count > min)
            {
                while (w > floor && w[-1] != sep)
                    w--;
                if (w > floor)
                    w--;                /* auch den Trenner davor */
                count--;
            }
            continue;
        }
        if (count > 0)
            *w++ = sep;
        memmove (w, start, len);
        w += len;
        count++;
    }
    *w = '\0';
}

/* Namen der DOS-Geräte. Ein Dateiname mit diesem Stamm (vor dem ersten Punkt)
 * meint unter DOS in jedem Ordner das Gerät, nicht eine Datei. */
int
dos_device_name (const char *name)
{
    static const char *const dev[] = {
        "CON", "PRN", "AUX", "NUL", "CLOCK$", "COM1", "COM2", "COM3", "COM4", "LPT1", "LPT2",
        "LPT3", "LPT4", NULL
    };
    char stem[9];
    size_t n = strcspn (name, ".");
    int i;

    /* DOS vergleicht nur die ersten 8 Zeichen und ignoriert Leerzeichen am Ende */
    while (n > 0 && name[n - 1] == ' ')
        n--;
    if (n == 0 || n > 8)
        return 0;
    memcpy (stem, name, n);
    stem[n] = '\0';
    for (i = 0; dev[i] != NULL; i++)
        if (str_icmp (stem, dev[i]) == 0)
            return 1;
    return 0;
}

/* Zeitzonen für die Auswahlliste in den Netzwerk-Einstellungen (Namen
 * höchstens 46 Zeichen: so breit ist das Feld im Dialog).
 *
 * Wofür NCN sie braucht: Server liefern Dateizeiten in Weltzeit (SMB immer,
 * FTP bei MLSD/MDTM/MFMT), die Uhr eines DOS-PCs geht nach Ortszeit. Mit der
 * falschen Zone zeigt NCN Zeiten um Stunden verschoben an und setzt sie beim
 * Kopieren so; Zertifikate (FTP über TLS) prüft es gegen Weltzeit. Für die
 * Anmeldung und Signing bei SMB 2/3 spielt sie keine Rolle.
 *
 * Jede Angabe nennt ihre Sommerzeitregel ausdrücklich: Ohne Regel nähme die
 * C-Bibliothek von DJGPP die amerikanische (unter DOS gibt es keine Datei
 * "posixrules"). Umgestellt wird überall in der EU um 01:00 Weltzeit. */
const tz_zone tz_zones[] = {
    { "Deutschland und Mitteleuropa (MEZ/MESZ)", "CET-1CEST,M3.5.0,M10.5.0/3" },
    { "Großbritannien, Irland, Portugal (WEZ/WESZ)", "WET0WEST,M3.5.0/1,M10.5.0" },
    { "Finnland, Griechenland, Baltikum (OEZ/OESZ)", "EET-2EEST,M3.5.0/3,M10.5.0/4" },
    { "Türkei, Moskau (UTC+3, ohne Sommerzeit)", "MSK-3" },
    { "Weltzeit UTC (ohne Sommerzeit)", "UTC0" },
    { "USA Ostküste: New York (EST/EDT)", "EST5EDT,M3.2.0,M11.1.0" },
    { "USA Mitte: Chicago (CST/CDT)", "CST6CDT,M3.2.0,M11.1.0" },
    { "USA Westküste: Los Angeles (PST/PDT)", "PST8PDT,M3.2.0,M11.1.0" },
};
const int tz_zone_count = (int) (sizeof (tz_zones) / sizeof (tz_zones[0]));

/* Index der Zone mit genau dieser Angabe, sonst -1 (eigene Angabe) */
int
tz_find (const char *tz)
{
    int i;

    for (i = 0; i < tz_zone_count; i++)
        if (strcmp (tz, tz_zones[i].tz) == 0)
            return i;
    return -1;
}
