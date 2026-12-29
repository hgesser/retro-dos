/* Copyright (c) 2026 Kopf2k. SPDX-License-Identifier: MPL-2.0
 * This Source Code Form is subject to the terms of the Mozilla Public License,
 * v. 2.0. If a copy of the MPL was not distributed with this file, You can
 * obtain one at https://mozilla.org/MPL/2.0/. */
/*
 * Dateisystem-Schicht für Retro-DOS: lokale Laufwerke. Aus vfs.c von NCN 0.8,
 * die Zugriffe gehen hier direkt an das BDOS. Lange Namen kann es selbst.
 */
#include <ctype.h>
#include <dir.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bdos.h"
#include "internal.h"           /* __set_errno */
#include "ncn.h"

/* ------------------------------------------------------------------ Fehler */

static char err_text[300];

const char *
vfs_error (void)
{
    return err_text[0] != '\0' ? err_text : tr ("Unbekannter Fehler");
}

void
vfs_set_error (const char *fmt, ...)
{
    va_list ap;

    va_start (ap, fmt);
    vsnprintf (err_text, sizeof (err_text), tr (fmt), ap);
    va_end (ap);
}

static const char *errno_german (int e);

const char *
errno_text (int e)
{
    return tr (errno_german (e));
}

static const char *
errno_german (int e)
{
    switch (e)
    {
    case ENOENT: return tr ("Datei oder Ordner nicht gefunden");
    case EACCES: return tr ("Zugriff verweigert (schreibgeschützt oder in Benutzung)");
    case EEXIST: return tr ("Existiert bereits");
    case ENOSPC: return tr ("Datenträger voll");
    case ENOTEMPTY: return tr ("Ordner ist nicht leer");
    case EXDEV: return tr ("Anderes Laufwerk");
    case EMFILE: return tr ("Zu viele offene Dateien");
    case ENOMEM: return tr ("Zu wenig Speicher");
    case EINVAL: return tr ("Ungültiger Name");
    case EIO: return tr ("Ein-/Ausgabefehler");
    default: return strerror (e);
    }
}

static int
fail_errno (void)
{
    vfs_set_error ("%s", errno_text (errno));
    return -1;
}

/* Ergebnis eines BDOS-Aufrufs: ab 0 in Ordnung, sonst Text merken */
static long long
result (uint64_t r)
{
    if ((int64_t) r >= 0)
        return (long long) r;
    __set_errno ((int64_t) r);
    return fail_errno ();
}

/* ------------------------------------------------------------------ lokal */

static time_t
dos_to_time (unsigned date, unsigned tim)
{
    struct tm tm;

    memset (&tm, 0, sizeof (tm));
    tm.tm_year = ((date >> 9) & 0x7F) + 80;
    tm.tm_mon = ((date >> 5) & 0x0F) - 1;
    tm.tm_mday = date & 0x1F;
    tm.tm_hour = (tim >> 11) & 0x1F;
    tm.tm_min = (tim >> 5) & 0x3F;
    tm.tm_sec = (tim & 0x1F) * 2;
    tm.tm_isdst = -1;
    return mktime (&tm);
}

/* Jede lokale Operation prüft ihren Pfad zuerst. Angenommen wird nur ein
 * vollständiger Pfad "X:\...". Abgewiesen werden:
 *  - leere und relative Pfade und PATH_INVALID von path_join: Ein leerer Pfad
 *    hieße für DOS "aktuelles Verzeichnis", und Löschen dort wäre verheerend.
 *  - Platzhalter und Zeichen, die DOS in Namen nicht kennt
 *  - Gerätenamen (CON, NUL, COM1 ...): DOS öffnet dafür in jedem Ordner das
 *    Gerät. Eine Datei "CON.TXT" von einer Freigabe würde sonst auf den
 *    Bildschirm, "COM1" auf die serielle Schnittstelle geschrieben.
 *  - Namen nur aus Punkten und Leerzeichen sowie Namen mit Punkt oder
 *    Leerzeichen am Ende: "." und ".." sind in einem fertigen Pfad längst
 *    aufgelöst, "..." heißt unter Windows 9x "zwei Ordner höher", und was am
 *    Ende steht, lässt DOS stillschweigend weg ("A." wäre die Datei "A"). */
static int
loc_check (const char *path)
{
    const char *p;

    if (vfs_is_net (path) || !path_is_abs (path) || strlen (path) >= NCN_PATH)
    {
        vfs_set_error ("Ungültiger oder zu langer Pfad");
        return -1;
    }
    for (p = path + 2; *p; p++)
        if ((unsigned char) *p < ' ' || strchr ("*?\"<>|:", *p) != NULL)
        {
            vfs_set_error ("Der Name enthält ein Zeichen, das DOS nicht erlaubt");
            return -1;
        }
    for (p = path + 3; *p;)
    {
        char part[NCN_NAMELEN];
        size_t len = strcspn (p, "\\/");

        snprintf (part, sizeof (part), "%.*s", (int) len, p);
        if (dos_device_name (part))
        {
            vfs_set_error ("\"%s\" ist unter DOS ein Gerätename\nund kann keine Datei sein", part);
            return -1;
        }
        if (len > 0 && (p[len - 1] == '.' || p[len - 1] == ' '))
        {
            if (strcmp (part, ".") == 0 || strcmp (part, "..") == 0)
                vfs_set_error ("Ungültiger Pfad (\"%s\" ist hier nicht erlaubt)", part);
            else
                vfs_set_error ("\"%s\": Namen aus Punkten oder mit Punkt oder\n"
                               "Leerzeichen am Ende kann DOS nicht anlegen", part);
            return -1;
        }
        p += len;
        while (*p == '\\' || *p == '/')
            p++;
    }
    return 0;
}

/* Eintrag zu einem Pfad ohne Platzhalter suchen, 0 = gefunden */
static int
find_entry (const char *path, struct find_data *d)
{
    return result (bdos_call2 (0x4E, (uint64_t) path, (uint64_t) d)) < 0 ? -1 : 0;
}

static void
fill_entry (fentry *fe, const struct find_data *d)
{
    snprintf (fe->name, sizeof (fe->name), "%s", d->name);
    fe->size = d->size;
    fe->mtime = dos_to_time (d->date, d->time);
    fe->attr = d->attr & (A_RDONLY | A_HIDDEN | A_SYSTEM | A_DIR | A_ARCH);
    fe->marked = 0;
}

static int
loc_list (const char *dir, fentry **out, int *count)
{
    struct find_data d;
    char pat[NCN_PATH];
    fentry *e = NULL, *ne;
    int n = 0, cap = 0;
    int64_t rc;

    if (loc_check (dir) != 0)
        return -1;
    if (path_join (pat, dir, "*") != 0)
    {
        vfs_set_error ("Pfad zu lang");
        return -1;
    }
    rc = (int64_t) bdos_call2 (0x4E, (uint64_t) pat, (uint64_t) &d);
    if (rc < 0 && rc != ERR_NOT_FOUND)
        return (int) result ((uint64_t) rc);
    for (; rc == 0; rc = (int64_t) bdos_call (0x4F, (uint64_t) &d))
    {
        if (strcmp (d.name, ".") == 0 || strcmp (d.name, "..") == 0)
            continue;
        if (n == cap)
        {
            /* Der Speicher ist knapp: nicht verdoppeln */
            cap += 64;
            ne = realloc (e, (size_t) cap * sizeof (fentry));
            if (ne == NULL)
            {
                free (e);
                vfs_set_error ("Zu wenig Speicher");
                return -1;
            }
            e = ne;
        }
        fill_entry (&e[n++], &d);
    }
    *out = e;
    *count = n;
    return 0;
}

static int
loc_stat (const char *path, fentry *fe)
{
    struct find_data d;

    memset (fe, 0, sizeof (*fe));
    if (loc_check (path) != 0)
        return -1;
    if (path_is_root (path))
    {
        snprintf (fe->name, sizeof (fe->name), "%s", path);
        fe->attr = A_DIR;
        return 0;
    }
    if (find_entry (path, &d) != 0)
        return -1;
    fill_entry (fe, &d);
    return 0;
}

/* Ein geöffnetes "h" ist die Nummer vom BDOS plus 1, damit es nie NULL ist */
#define HANDLE(h) ((uint64_t) (uintptr_t) (h) - 1)

static void *
loc_open (const char *path, int write)
{
    long long h;

    if (loc_check (path) != 0)
        return NULL;
    h = result (write ? bdos_call2 (0x3C, (uint64_t) path, 0) : bdos_call2 (0x3D, (uint64_t) path, OPEN_READ));
    return h < 0 ? NULL : (void *) (uintptr_t) (h + 1);
}

static long
loc_read (void *h, void *buf, long n)
{
    return (long) result (bdos_call3 (0x3F, HANDLE (h), (uint64_t) buf, (uint64_t) n));
}

static long
loc_write (void *h, const void *buf, long n)
{
    long r = (long) result (bdos_call3 (0x40, HANDLE (h), (uint64_t) buf, (uint64_t) n));

    if (r >= 0 && r < n)
        return (long) result ((uint64_t) ERR_FULL);
    return r;
}

static long long
loc_seek (void *h, long long off)
{
    return result (bdos_call3 (0x42, HANDLE (h), (uint64_t) off, SEEK_FROM_START));
}

static long long
loc_size (void *h)
{
    long long pos = result (bdos_call3 (0x42, HANDLE (h), 0, SEEK_FROM_POS)), size;

    if (pos < 0)
        return -1;
    size = result (bdos_call3 (0x42, HANDLE (h), 0, SEEK_FROM_END));
    return loc_seek (h, pos) < 0 ? -1 : size;
}

static int
loc_close (void *h)
{
    return result (bdos_call (0x3E, HANDLE (h))) < 0 ? -1 : 0;
}

static int
loc_mkdir (const char *path)
{
    if (loc_check (path) != 0)
        return -1;
    return result (bdos_call (0x39, (uint64_t) path)) < 0 ? -1 : 0;
}

/* Ein aktuelles Verzeichnis lässt das BDOS nicht löschen oder verschieben.
 * Hat nur NCN es für ein Programm dazu gemacht, geht es zurück zur Wurzel */
static int64_t
leave_dir (const char *path, int64_t rc)
{
    char root[4] = "?:\\";

    if (rc != ERR_CURRENT)
        return 0;
    root[0] = path[0];
    return (int64_t) bdos_call (0x3B, (uint64_t) root) == 0;
}

static int
loc_rmdir (const char *path)
{
    int64_t rc;

    if (loc_check (path) != 0)
        return -1;
    if (path_is_root (path))
    {
        vfs_set_error ("Das Hauptverzeichnis kann nicht gelöscht werden");
        return -1;
    }
    rc = (int64_t) bdos_call (0x3A, (uint64_t) path);
    if (leave_dir (path, rc))
        rc = (int64_t) bdos_call (0x3A, (uint64_t) path);
    return result ((uint64_t) rc) < 0 ? -1 : 0;
}

static int
loc_unlink (const char *path)
{
    if (loc_check (path) != 0)
        return -1;
    return result (bdos_call (0x41, (uint64_t) path)) < 0 ? -1 : 0;
}

/* Ein vorhandenes Ziel ersetzt das BDOS nie */
static int
loc_rename (const char *from, const char *to)
{
    int64_t rc;

    if (loc_check (from) != 0 || loc_check (to) != 0)
        return -1;
    rc = (int64_t) bdos_call2 (0x56, (uint64_t) from, (uint64_t) to);
    if (leave_dir (from, rc))
        rc = (int64_t) bdos_call2 (0x56, (uint64_t) from, (uint64_t) to);
    return result ((uint64_t) rc) < 0 ? -1 : 0;
}

static int
loc_setattr (const char *path, unsigned attr)
{
    if (loc_check (path) != 0)
        return -1;
    return result (bdos_call2 (0x7143, (uint64_t) path, attr & (A_RDONLY | A_HIDDEN | A_SYSTEM | A_ARCH))) < 0 ? -1 : 0;
}

static int
loc_settime (const char *path, time_t t)
{
    struct tm tm = *localtime (&t);
    int64_t attr, h, rc;

    if (loc_check (path) != 0)
        return -1;
    attr = result (bdos_call (0x43, (uint64_t) path));
    if (attr < 0)
        return -1;
    /* Schreibgeschützte Dateien lassen sich nicht zum Schreiben öffnen */
    if ((attr & A_RDONLY) && loc_setattr (path, (unsigned) attr & ~A_RDONLY) != 0)
        return -1;
    h = (int64_t) bdos_call2 (0x3D, (uint64_t) path, OPEN_BOTH);
    rc = h;
    if (h >= 0)
    {
        rc = (int64_t) bdos_call3 (0x57, (uint64_t) h,
                                   (uint64_t) ((tm.tm_year - 80) << 9 | (tm.tm_mon + 1) << 5 | tm.tm_mday),
                                   (uint64_t) (tm.tm_hour << 11 | tm.tm_min << 5 | tm.tm_sec / 2));
        h = (int64_t) bdos_call (0x3E, (uint64_t) h);
        if (rc >= 0)
            rc = h;
    }
    bdos_call2 (0x7143, (uint64_t) path, (uint64_t) attr);
    return result ((uint64_t) rc) < 0 ? -1 : 0;
}

/* Erst die Zeit: Das Schließen der Datei setzt das Archiv-Attribut */
static int
loc_setmeta (const char *path, int is_dir, int set_attr, unsigned attr, time_t t)
{
    int rc = 0;

    if (t != 0 && !is_dir)
        rc = loc_settime (path, t);
    if (set_attr && loc_setattr (path, attr) != 0)
        rc = -1;
    return rc;
}

static int
loc_freespace (const char *path, unsigned long long *fr, unsigned long long *total)
{
    struct drive_info info;

    if (!isalpha ((unsigned char) path[0]) || path[1] != ':')
    {
        vfs_set_error ("Ungültiger Pfad");
        return -1;
    }
    if (result (bdos_call2 (0x36, (uint64_t) (toupper ((unsigned char) path[0]) - 'A' + 1), (uint64_t) &info)) < 0)
        return -1;
    *fr = info.free;
    *total = info.total;
    return 0;
}

vfs_ops vfs_local = {
    "lokal",
    loc_list, loc_stat, loc_open, loc_read, loc_write, loc_seek, loc_size, loc_close,
    loc_mkdir, loc_rmdir, loc_unlink, loc_rename, loc_setattr, loc_settime, loc_freespace,
    loc_setmeta
};

/* Pfade im Netz (//server, ftp://) weist loc_check ab */
vfs_ops *
vfs_for (const char *path)
{
    (void) path;
    return &vfs_local;
}

/* ------------------------------------------------------------------ Namen */

/* Pfad mit kurzen Namen: all = jeden Teil kürzen, sonst nur Namen mit
 * Zeichen, die auf der Befehlszeile etwas anderes bedeuten */
static int
short_path (const char *path, char *out, int all)
{
    char try[NCN_PATH], part[NCN_NAMELEN];
    struct find_data d;
    const char *p = path + 3;
    size_t n = 3;

    snprintf (out, NCN_PATH, "%c:\\", toupper ((unsigned char) path[0]));
    while (*p)
    {
        size_t len = strcspn (p, "\\/");

        snprintf (part, sizeof (part), "%.*s", (int) len, p);
        if (all || strpbrk (part, " &%<>|^,;=") != NULL)
        {
            snprintf (try, sizeof (try), "%s%s", out, part);
            if (find_entry (try, &d) != 0)
                return -1;
            snprintf (part, sizeof (part), "%s", d.short_name);
        }
        p += len;
        while (*p == '\\' || *p == '/')
            p++;
        if (n + strlen (part) + 2 > NCN_PATH)
        {
            vfs_set_error ("Pfad zu lang");
            return -1;
        }
        strcpy (out + n, part);
        if (*p)
            strcat (out, "\\");
        n = strlen (out);
    }
    return 0;
}

/* Pfad, wie er in einen Befehl passt */
int
vfs_dos_path (const char *path, char *out)
{
    return loc_check (path) != 0 ? -1 : short_path (path, out, 0);
}

/* Dieselbe Datei, auch über den kurzen Namen oder andere Schreibweise? */
int
vfs_same_file (const char *a, const char *b)
{
    char sa[NCN_PATH], sb[NCN_PATH];

    if (str_icmp (a, b) == 0)
        return 1;
    if (loc_check (a) != 0 || loc_check (b) != 0 || short_path (a, sa, 1) != 0 || short_path (b, sb, 1) != 0)
        return 0;
    return str_icmp (sa, sb) == 0;
}

int vfs_local_lfn (const char *path) { (void) path; return 1; }
const char *vfs_lfn_mode (const char *path) { (void) path; return tr ("ja (über DOS)"); }
void vfs_long_path (char *path) { (void) path; }
void vfs_local_changed (void) { }
const char *vfs_local_note (void) { return ""; }

/* ------------------------------------------------------------------ Laufwerke */

int
getcwd_drive (int d, char *buf, int size)
{
    char dir[PATH_SIZE];
    int n;

    if ((int64_t) bdos_call2 (0x47, (uint64_t) d, (uint64_t) dir) < 0)
        return -1;
    n = snprintf (buf, (size_t) size, "%c:\\%s", 'A' + d - 1, dir);
    return n < 0 || n >= size ? -1 : 0;
}

int
drive_exists (int d)
{
    char buf[NCN_PATH];

    return getcwd_drive (d, buf, sizeof (buf)) == 0;
}
