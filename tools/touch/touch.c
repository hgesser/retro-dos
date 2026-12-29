// Retro-DOS
// touch.c: Dateien auf die jetzige Zeit setzen oder leer anlegen
//
// touch [-c] Datei ...     -c = fehlende Dateien nicht anlegen

#include <stdint.h>
#include "bdos.h"

#define NAME_SIZE 512           // Pfad und langer Name

static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

static void copy(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

// nächstes Wort lesen, "..." hält Leerzeichen zusammen
static const char *word(char *dst, const char *s)
{
    int quoted = 0, n = 0;
    for (; *s && (quoted || *s != ' '); s++) {
        if (*s == '"') quoted = !quoted;
        else if (n < PATH_SIZE - 1) dst[n++] = *s;
    }
    dst[n] = 0;
    while (*s == ' ') s++;
    return s;
}

static int has_wildcard(const char *s)
{
    for (; *s; s++)
        if (*s == '*' || *s == '?') return 1;
    return 0;
}

// Stelle hinter dem letzten \ oder : eines Pfads
static char *last_part(char *path)
{
    char *last = path;
    for (; *path; path++)
        if (*path == '\\' || *path == '/' || *path == ':')
            last = path + 1;
    return last;
}

static void out_error(const char *name, int64_t error)
{
    out("touch: ");
    out(name);
    out(": ");
    switch (error) {
        case ERR_DRIVE:  out("Ungültiges Laufwerk");   break;
        case ERR_PATH:   out("Pfad nicht gefunden");   break;
        case ERR_ACCESS: out("Zugriff verweigert");    break;
        case ERR_NAME:   out("Ungültiger Dateiname");  break;
        case ERR_FULL:   out("Datenträger voll");      break;
        default:         out("Datei nicht gefunden");
    }
    out("\r\n");
}

// eine Datei, 0 = in Ordnung
static int touch(const char *name, int create)
{
    int64_t handle = bdos_call2(0x3D, (uint64_t)name, OPEN_WRITE);
    if (handle == ERR_NOT_FOUND) {
        if (!create) return 0;
        handle = bdos_call2(0x3C, (uint64_t)name, 0);  // bekommt die jetzige Zeit
    }
    if (handle < 0) {
        out_error(name, handle);
        return 1;
    }

    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    uint64_t date = (t.year - 1980) << 9 | t.month << 5 | t.day;
    uint64_t time = t.hour << 11 | t.minute << 5 | t.second / 2;
    int64_t error = bdos_call3(0x57, handle, date, time);

    int64_t closed = bdos_call(0x3E, handle);       // schreibt den Eintrag
    if (error == 0) error = closed;
    if (error != 0) out_error(name, error);
    return error != 0;
}

// Muster auflösen, das macht unter Unix die Shell
static int touch_all(char *pattern, int create)
{
    struct find_data f;
    char name[NAME_SIZE];
    int failed = 0, found = 0;

    int64_t r = bdos_call2(0x4E, (uint64_t)pattern, (uint64_t)&f);
    if (r != 0) {
        out_error(pattern, r);
        return 1;
    }
    copy(name, pattern);
    char *last = name + (last_part(pattern) - pattern);
    for (; r == 0; r = bdos_call(0x4F, (uint64_t)&f)) {
        if (f.attr & (FILE_HIDDEN | FILE_DIR)) continue;
        copy(last, f.name);
        failed |= touch(name, create);
        found = 1;
    }
    if (!found) out_error(pattern, ERR_NOT_FOUND);
    return failed || !found;
}

uint64_t dos_main(const char *args)
{
    char name[PATH_SIZE];
    int create = 1, files = 0, failed = 0;

    while (*args == ' ') args++;
    while (*args) {
        args = word(name, args);
        if (files == 0 && name[0] == '-' && name[1] == 'c' && name[2] == 0) {
            create = 0;
            continue;
        }
        files++;
        failed |= has_wildcard(name) ? touch_all(name, create)
                                     : touch(name, create);
    }
    if (files == 0) {
        out("Aufruf: touch [-c] Datei ...\r\n"
            "  -c  fehlende Dateien nicht anlegen\r\n");
        return 1;
    }
    return failed;
}
