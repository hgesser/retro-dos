// Retro-DOS
// command.c

#include <stdint.h>
#include "bdos.h"

#define OS_NAME "Retro DOS"
#define OS_VERSION "0.1"

#define LINE_SIZE 128           // Eingabezeile mit Ende-Null, höchstens 255
#define SCREEN_WIDTH 80

// Vergleich ohne Unterschied von Groß- und Kleinschreibung
static int equal(const char *a, const char *b)
{
    for (;; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? *a + ('a' - 'A') : *a;
        char y = *b >= 'A' && *b <= 'Z' ? *b + ('a' - 'A') : *b;
        if (x != y) return 0;
        if (x == 0) return 1;
    }
}

static int length(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

static void copy(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

// Ausgabe für Programme, geht über das BDOS
static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

static void spaces(int n)
{
    while (n-- > 0)
        bdos_call(0x02, ' ');
}

// Zahl rechtsbündig mit Tausenderpunkten
static void out_num(uint64_t n, int width)
{
    char buf[32];
    char *p = &buf[31];
    int digits = 0;

    *p = 0;
    do {
        if (digits > 0 && digits % 3 == 0) *--p = '.';
        *--p = '0' + n % 10;
        n /= 10;
        digits++;
    } while (n > 0);
    spaces(width - length(p));
    out(p);
}

static void out_2(unsigned n)           // zwei Ziffern
{
    bdos_call(0x02, '0' + n / 10 % 10);
    bdos_call(0x02, '0' + n % 10);
}

// nächstes Wort nach dst kopieren, liefert den Rest der Zeile.
// "..." hält Leerzeichen zusammen, ein / beginnt ein neues Wort
static const char *word(char *dst, const char *s)
{
    int quoted = 0, n = 0;

    while (*s == ' ') s++;
    while (*s && (quoted || *s != ' ')) {
        if (*s == '"') {
            quoted = !quoted;
            s++;
            continue;
        }
        if (*s == '/' && n > 0 && !quoted) break;
        dst[n++] = *s++;
    }
    dst[n] = 0;
    while (*s == ' ') s++;
    return s;
}

// ".com" anhängen, wenn kein Punkt im Namen steht
static void com_name(char *dst, const char *src)
{
    int dot = 0;
    while (*src) {
        if (*src == '.') dot = 1;
        if (*src == '\\') dot = 0;      // Punkte im Pfad zählen nicht
        *dst++ = *src++;
    }
    if (!dot)
        for (src = ".com"; *src; )
            *dst++ = *src++;
    *dst = 0;
}

static uint64_t find_first(const char *pattern, struct find_data *f)
{
    return bdos_call2(0x4E, (uint64_t)pattern, (uint64_t)f);
}

static uint64_t find_next(struct find_data *f)
{
    return bdos_call(0x4F, (uint64_t)f);
}

static int is_separator(char c)
{
    return c == '\\' || c == '/';
}

// Stelle hinter dem letzten \ oder : eines Pfads
static char *last_part(char *path)
{
    char *last = path;
    for (; *path; path++)
        if (is_separator(*path) || *path == ':')
            last = path + 1;
    return last;
}

// Muster für dir vervollständigen:
// "" -> "*.*", "spiele" -> "spiele\*.*", "hello" -> "hello.*"
static void complete_pattern(char *pattern)
{
    char *last = last_part(pattern);
    char *end = last + length(last);

    if (*last == 0) {
        copy(last, "*.*");
        return;
    }
    int64_t attr = bdos_call(0x43, (uint64_t)pattern);
    if (attr >= 0 && (attr & FILE_DIR)) {
        copy(end, "\\*.*");
        return;
    }
    while (*last && *last != '.') last++;
    if (*last == 0) copy(end, ".*");
}

// eine Zeile: Datum, Uhrzeit, Größe, (kurzer Name,) Name
static void dir_line(const struct find_data *f, int show_short)
{
    out_2(f->date & 31);        out(".");
    out_2(f->date >> 5 & 15);   out(".");
    unsigned year = 1980 + (f->date >> 9);
    out_2(year / 100);
    out_2(year % 100);          out("  ");
    out_2(f->time >> 11);       out(":");
    out_2(f->time >> 5 & 63);

    if (f->attr & FILE_DIR) out("          <DIR>");
    else                    out_num(f->size, 15);
    out("  ");
    if (show_short) {
        int same = equal(f->name, f->short_name);
        out(same ? "" : f->short_name);
        spaces(14 - (same ? 0 : length(f->short_name)));
    }
    out(f->name);
    out("\r\n");
}

// Breite eines Namens bei dir /w, Verzeichnisse stehen in [ ]
static int wide_length(const struct find_data *f)
{
    return length(f->name) + (f->attr & FILE_DIR ? 2 : 0);
}

// Versteckte Dateien zeigt dir nicht an. "." und ".." schon,
// macOS markiert sie nur ebenfalls als versteckt
static int visible(const struct find_data *f)
{
    return !(f->attr & FILE_HIDDEN) || equal(f->name, ".")
           || equal(f->name, "..");
}

static void dir(const char *args)
{
    char pattern[LINE_SIZE + 8];
    char w[LINE_SIZE];
    int wide = 0, show_short = 0;

    pattern[0] = 0;
    while (*args) {
        args = word(w, args);
        if (equal(w, "/w")) {
            wide = 1;
        } else if (equal(w, "/x")) {
            show_short = 1;
        } else if (w[0] == '/') {
            out("Ungültiger Parameter: ");
            out(w);
            out("\r\n");
            return;
        } else {
            copy(pattern, w);
        }
    }

    // Kopf
    char full[PATH_SIZE];
    complete_pattern(pattern);
    int64_t error = bdos_call2(0x60, (uint64_t)pattern, (uint64_t)full);
    if (error != 0) {
        out(error == -2 ? "Ungültiges Laufwerk\r\n" : "Pfad nicht gefunden\r\n");
        return;
    }
    char letter[] = { full[0], 0 };
    char *end = last_part(full);
    if (end > full + 3) end--;              // \ am Ende nur bei "A:\"
    *end = 0;

    struct drive_info drive;
    bdos_call2(0x36, letter[0] - 'A' + 1, (uint64_t)&drive);
    out(" Datenträger in Laufwerk ");
    out(letter);
    out(drive.label[0] ? ": ist " : ": hat keinen Namen");
    out(drive.label);
    out("\r\n Verzeichnis von ");
    out(full);
    out("\r\n\r\n");

    struct find_data f;

    // Spaltenbreite für /w: der längste Name bestimmt sie
    int width = 16, columns = 1, column = 0;
    if (wide) {
        for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f))
            if (visible(&f) && wide_length(&f) + 2 > width)
                width = wide_length(&f) + 2;
        if (width < SCREEN_WIDTH)
            columns = SCREEN_WIDTH / width;
    }

    unsigned files = 0, dirs = 0;
    uint64_t bytes = 0;
    for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f)) {
        if (!visible(&f)) continue;
        if (f.attr & FILE_DIR) {
            dirs++;
        } else {
            files++;
            bytes += f.size;
        }
        if (!wide) {
            dir_line(&f, show_short);
            continue;
        }
        if (f.attr & FILE_DIR) out("[");
        out(f.name);
        if (f.attr & FILE_DIR) out("]");
        if (++column == columns) {
            out("\r\n");
            column = 0;
        } else {
            spaces(width - wide_length(&f));
        }
    }
    if (column > 0) out("\r\n");

    if (files + dirs == 0) {
        out("Datei nicht gefunden\r\n");
        return;
    }
    out_num(files, 9);
    out(" Datei(en)      ");
    out_num(bytes, 15);
    out(" Byte\r\n");
    out_num(dirs, 9);
    out(" Verzeichnis(se)");
    out_num(drive.free, 15);
    out(" Byte frei\r\n");
}

// aktuellen Pfad ausgeben, drive: 0 = aktuelles Laufwerk, 1 = A:, ...
static void out_path(int drive)
{
    char path[PATH_SIZE];
    if (bdos_call2(0x47, drive, (uint64_t)path) != 0) {
        out("Ungültiges Laufwerk");
        return;
    }
    if (drive == 0) drive = bdos_call(0x19, 0) + 1;
    bdos_call(0x02, 'A' + drive - 1);
    out(":\\");
    out(path);
}

static int is_letter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Laufwerk zu "b:", 1 = A:, ...; 0 = etwas anderes
static int drive_name(const char *s)
{
    if (!is_letter(s[0]) || s[1] != ':' || s[2] != 0) return 0;
    return (s[0] | 0x20) - 'a' + 1;
}

static void cd(const char *args)
{
    char path[LINE_SIZE];
    word(path, args);

    if (path[0] == 0 || drive_name(path)) {     // nur anzeigen
        out_path(drive_name(path));
        out("\r\n");
        return;
    }
    int64_t error = bdos_call(0x3B, (uint64_t)path);
    if (error != 0)
        out(error == -2 ? "Ungültiges Laufwerk\r\n"
                        : "Ungültiges Verzeichnis\r\n");
}

static void out_error(int64_t error)
{
    switch (error) {
        case ERR_DRIVE:    out("Ungültiges Laufwerk\r\n");        break;
        case ERR_PATH:     out("Pfad nicht gefunden\r\n");        break;
        case ERR_TOO_MANY: out("Zu viele offene Dateien\r\n");    break;
        case ERR_ACCESS:   out("Zugriff verweigert\r\n");         break;
        case ERR_NAME:     out("Ungültiger Dateiname\r\n");       break;
        case ERR_FULL:     out("Datenträger voll\r\n");           break;
        case ERR_EXISTS:   out("Name ist schon vergeben\r\n");    break;
        case ERR_NOT_EMPTY: out("Verzeichnis ist nicht leer\r\n"); break;
        case ERR_CURRENT:  out("Verzeichnis ist gerade aktuell\r\n"); break;
        case ERR_DEVICE:   out("Nicht auf ein anderes Laufwerk möglich\r\n");
                           break;
        default:           out("Datei nicht gefunden\r\n");
    }
}

// Textdatei anzeigen
static void type(const char *args)
{
    char path[LINE_SIZE];
    char in[512], text[512 + 8];
    int  used = 0;                      // Zeichen in text
    int  column = 0;
    char last = 0;
    int64_t n = 0;

    word(path, args);
    if (path[0] == 0) {
        out("Dateiname fehlt\r\n");
        return;
    }
    int64_t handle = bdos_call2(0x3D, (uint64_t)path, OPEN_READ);
    if (handle < 0) {
        out_error(handle);
        return;
    }

    int done = 0;
    while (!done
           && (n = bdos_call3(0x3F, handle, (uint64_t)in, sizeof in)) > 0) {
        for (int i = 0; i < n; i++) {
            char c = in[i];
            if (c == 0x1A) {            // Strg-Z: Textende bei CP/M und DOS
                done = 1;
                break;
            }
            if (c == '\t') {            // bis zur nächsten Achterspalte
                do {
                    text[used++] = ' ';
                    column++;
                } while (column % 8 != 0);
            } else {
                if (c == '\n' && last != '\r') {   // Zeilenende vom Mac
                    text[used++] = '\r';
                    column = 0;
                }
                text[used++] = c;
                if (c == '\r') column = 0;
                else if (c != '\n') column++;
            }
            last = c;
            if (used >= 512) {
                bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
                used = 0;
            }
        }
    }
    bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
    bdos_call(0x3E, handle);
    if (column > 0) out("\r\n");
    if (n < 0) out("Lesefehler\r\n");
}

static int is_dir(const char *path)
{
    int64_t attr = bdos_call(0x43, (uint64_t)path);
    return attr >= 0 && (attr & FILE_DIR);
}

static int has_wildcard(const char *s)
{
    for (; *s; s++)
        if (*s == '*' || *s == '?') return 1;
    return 0;
}

// Ein Verzeichnis als Quelle meint alles darin
static void add_all_files(char *path)
{
    char *last = last_part(path);
    if (*last == 0)        copy(last, "*.*");
    else if (is_dir(path)) copy(path + length(path), "\\*.*");
}

// Frage mit einem Buchstaben beantworten, Ergebnis klein
static char ask(const char *question)
{
    out(question);
    char c = bdos_call(0x01, 0) | 0x20;
    out("\r\n");
    return c;
}

// Darf target überschrieben werden? *all merkt sich "Alle"
static int may_overwrite(const char *target, int *all)
{
    if (*all) return 1;
    out(target);
    char c = ask(" überschreiben (Ja/Nein/Alle)? ");
    if (c == 'a') *all = 1;
    return c == 'a' || c == 'j';
}

// eine Datei kopieren, f = Angaben zur Quelle oder 0. 0 = in Ordnung
static int copy_file(const char *from, const char *to,
                     const struct find_data *f)
{
    char buf[4096];
    int64_t error = 0, n;

    int64_t in = bdos_call2(0x3D, (uint64_t)from, OPEN_READ);
    if (in < 0) {
        out_error(in);
        return -1;
    }
    int64_t target = bdos_call(0x3C, (uint64_t)to);
    if (target < 0) {
        out_error(target);
        bdos_call(0x3E, in);
        return -1;
    }
    while ((n = bdos_call3(0x3F, in, (uint64_t)buf, sizeof buf)) > 0) {
        int64_t written = bdos_call3(0x40, target, (uint64_t)buf, n);
        if (written != n) {
            error = written < 0 ? written : ERR_FULL;
            break;
        }
    }
    if (n < 0) error = n;
    if (f && target > HANDLE_ERR)           // die Kopie behält die Zeit
        bdos_call3(0x57, target, f->date, f->time);
    bdos_call(0x3E, in);
    int64_t closed = bdos_call(0x3E, target);
    if (error == 0) error = closed;

    if (error != 0) {
        out_error(error);
        if (target > HANDLE_ERR)
            bdos_call(0x41, (uint64_t)to);  // halbe Kopie entfernen
        return -1;
    }
    return 0;
}

static void copy_command(const char *args)
{
    char from[LINE_SIZE + 8], to[LINE_SIZE + 8];
    char source[LINE_SIZE + 24], target[LINE_SIZE + 264];
    char full_source[PATH_SIZE], full_target[PATH_SIZE];
    struct find_data f;
    unsigned copied = 0;
    int all = 0;                            // nicht mehr nachfragen

    args = word(from, args);
    args = word(to, args);
    if (from[0] == 0) {
        out("Dateiname fehlt\r\n");
        return;
    }
    if (*args) {
        out("Zu viele Parameter\r\n");
        return;
    }

    // Ziel: Verzeichnis (dann mit \ am Ende) oder Dateiname
    int to_dir = *last_part(to) == 0;
    if (!to_dir && is_dir(to)) {
        copy(to + length(to), "\\");
        to_dir = 1;
    }
    if (equal(from, "con")) {
        if (to_dir)
            out("Dateiname fehlt\r\n");
        else if (copy_file(from, to, 0) == 0)
            out("        1 Datei(en) kopiert\r\n");
        return;
    }
    add_all_files(from);
    if (has_wildcard(from) && !to_dir && !equal(to, "con")) {
        out("Ziel ist kein Verzeichnis\r\n");
        return;
    }

    int64_t r = find_first(from, &f);
    if (r != 0) {
        out_error(r);
        return;
    }
    char *source_name = source + (last_part(from) - from);
    copy(source, from);
    for (; r == 0; r = find_next(&f)) {
        if (f.attr & (FILE_HIDDEN | FILE_DIR)) continue;
        copy(source_name, f.name);
        copy(target, to);
        if (to_dir) copy(target + length(target), f.name);
        if (has_wildcard(from)) {
            out(f.name);
            out("\r\n");
        }

        if (bdos_call2(0x60, (uint64_t)source, (uint64_t)full_source) == 0
            && bdos_call2(0x60, (uint64_t)target, (uint64_t)full_target) == 0
            && equal(full_source, full_target)) {
            out("Datei kann nicht auf sich selbst kopiert werden\r\n");
            continue;
        }
        copy(source_name, f.short_name);    // der ist immer eindeutig
        int64_t attr = bdos_call(0x43, (uint64_t)target);
        if (attr >= 0 && !(attr & FILE_DIR) && !may_overwrite(target, &all))
            continue;
        if (copy_file(source, target, &f) != 0) break;
        copied++;
    }
    out_num(copied, 9);
    out(" Datei(en) kopiert\r\n");
}

static void del(const char *args)
{
    char pattern[LINE_SIZE + 8], path[LINE_SIZE + 24];
    struct find_data f;
    unsigned found = 0;

    args = word(pattern, args);
    if (pattern[0] == 0) {
        out("Dateiname fehlt\r\n");
        return;
    }
    if (*args) {
        out("Zu viele Parameter\r\n");
        return;
    }
    add_all_files(pattern);
    char *last = last_part(pattern);
    if (equal(last, "*.*") || equal(last, "*")) {
        out("Alle Dateien im Verzeichnis werden gelöscht!\r\n");
        if (ask("Sind Sie sicher (J/N)? ") != 'j') return;
    }

    copy(path, pattern);
    char *name = path + (last - pattern);
    int64_t r = find_first(pattern, &f);
    if (r != 0) {
        out_error(r);
        return;
    }
    for (; r == 0; r = find_next(&f)) {
        if (f.attr & (FILE_HIDDEN | FILE_DIR)) continue;
        found++;
        copy(name, f.short_name);
        int64_t error = bdos_call(0x41, (uint64_t)path);
        if (error != 0) {
            out(f.name);
            out(": ");
            out_error(error);
        }
    }
    if (found == 0) out("Datei nicht gefunden\r\n");
}

// genau count Wörter lesen, liefert 0 und eine Meldung, wenn es nicht passt
static int parameters(const char *args, int count, char *a, char *b)
{
    args = word(a, args);
    if (count > 1) args = word(b, args);
    if (a[0] == 0 || (count > 1 && b[0] == 0)) {
        out("Name fehlt\r\n");
        return 0;
    }
    if (*args) {
        out("Zu viele Parameter\r\n");
        return 0;
    }
    return 1;
}

// md und rd
static void dir_command(int function, const char *args)
{
    char path[LINE_SIZE];
    if (!parameters(args, 1, path, 0)) return;
    int64_t error = bdos_call(function, (uint64_t)path);
    if (error != 0) out_error(error);
}

// Kurze Namen aller Treffer. ren und move sammeln sie zuerst, sonst
// könnte die Suche eine eben umbenannte Datei noch einmal finden
#define MAX_NAMES 4096
static char names[MAX_NAMES][13];

// Verzeichnisse zählen nur ohne Muster mit. Liefert die Anzahl
static int collect(const char *pattern)
{
    struct find_data f;
    int n = 0;
    int64_t r = find_first(pattern, &f);
    if (r != 0) {
        out_error(r);
        return 0;
    }
    for (; r == 0; r = find_next(&f)) {
        if (f.attr & FILE_HIDDEN) continue;
        if ((f.attr & FILE_DIR) && has_wildcard(pattern)) continue;
        if (n == MAX_NAMES) {
            out("Zu viele Dateien\r\n");
            return 0;
        }
        copy(names[n++], f.short_name);
    }
    if (n == 0) out("Datei nicht gefunden\r\n");
    return n;
}

// Muster auf einen Teil des Namens anwenden: * übernimmt den Rest,
// ? ein Zeichen. Liefert das Ende von dst
static char *mask_part(char *dst, const char *mask, const char *mask_end,
                       const char *name, const char *name_end)
{
    for (; mask < mask_end; mask++) {
        if (*mask == '*') {
            while (name < name_end) *dst++ = *name++;
        } else if (*mask == '?') {
            if (name < name_end) *dst++ = *name++;
        } else {
            *dst++ = *mask;
            if (name < name_end) name++;
        }
    }
    return dst;
}

// "*.bak" und "brief.txt" -> "brief.bak". Vor und hinter dem
// letzten Punkt wird getrennt ersetzt
static void apply_mask(char *dst, const char *mask, const char *name)
{
    const char *mask_end = mask + length(mask);
    const char *name_end = name + length(name);
    const char *mask_dot = mask_end, *name_dot = name_end;

    for (const char *s = mask; *s; s++)
        if (*s == '.') mask_dot = s;
    if (mask_dot < mask_end)                // sonst zählt der ganze Name
        for (const char *s = name; *s; s++)
            if (*s == '.') name_dot = s;

    dst = mask_part(dst, mask, mask_dot, name, name_dot);
    if (mask_dot < mask_end) {
        *dst++ = '.';
        if (name_dot < name_end) name_dot++;
        dst = mask_part(dst, mask_dot + 1, mask_end, name_dot, name_end);
    }
    *dst = 0;
}

static int64_t rename(const char *from, const char *to)
{
    return bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
}

static void ren(const char *args)
{
    char from[LINE_SIZE], mask[LINE_SIZE];
    char source[LINE_SIZE + 16], target[2 * LINE_SIZE + 264];
    struct find_data f;

    if (!parameters(args, 2, from, mask)) return;
    if (last_part(mask) != mask) {          // dafür gibt es move
        out("Der neue Name darf keinen Pfad enthalten\r\n");
        return;
    }
    int n = collect(from);
    int path = last_part(from) - from;      // Länge des Pfads
    copy(source, from);
    copy(target, from);
    for (int i = 0; i < n; i++) {
        copy(source + path, names[i]);
        if (find_first(source, &f) != 0) continue;
        apply_mask(target + path, mask, f.name);
        int64_t error = rename(source, target);
        if (error != 0) {
            out(f.name);
            out(": ");
            out_error(error);
        }
    }
}

// eine Datei oder ein Verzeichnis verschieben, 1 = verschoben
static int move_file(const char *from, const char *to,
                     const struct find_data *f, int *all)
{
    int64_t error = rename(from, to);
    int64_t attr = bdos_call(0x43, (uint64_t)to);

    if (error == ERR_EXISTS || (error == ERR_DEVICE && attr >= 0)) {
        if ((f->attr & FILE_DIR) || attr < 0 || (attr & FILE_DIR)) {
            out_error(ERR_EXISTS);
            return 0;
        }
        if (!may_overwrite(to, all)) return 0;
    }
    if (error == ERR_EXISTS) {
        error = bdos_call(0x41, (uint64_t)to);
        if (error == 0) error = rename(from, to);
    } else if (error == ERR_DEVICE && !(f->attr & FILE_DIR)) {
        if (copy_file(from, to, f) != 0) return 0;
        error = bdos_call(0x41, (uint64_t)from);
    }
    if (error != 0) out_error(error);
    return error == 0;
}

static void move(const char *args)
{
    char from[LINE_SIZE], to[LINE_SIZE + 8];
    char source[LINE_SIZE + 16], target[LINE_SIZE + 264];
    struct find_data f;
    unsigned moved = 0;
    int all = 0;

    if (!parameters(args, 2, from, to)) return;
    int to_dir = *last_part(to) == 0;
    if (!to_dir && is_dir(to)) {
        copy(to + length(to), "\\");
        to_dir = 1;
    }
    if (has_wildcard(from) && !to_dir) {
        out("Ziel ist kein Verzeichnis\r\n");
        return;
    }
    int n = collect(from);
    if (n == 0) return;
    int path = last_part(from) - from;
    copy(source, from);
    for (int i = 0; i < n; i++) {
        copy(source + path, names[i]);
        if (find_first(source, &f) != 0) continue;
        copy(target, to);
        if (to_dir) copy(target + length(target), f.name);
        if (has_wildcard(from)) {
            out(f.name);
            out("\r\n");
        }
        moved += move_file(source, target, &f, &all);
    }
    out_num(moved, 9);
    out(" Datei(en) oder Verzeichnis(se) verschoben\r\n");
}

// Programm starten: erst wie angegeben suchen, also im aktuellen
// Verzeichnis, dann in \dos, 0 = lief
static int run(const char *cmd, const char *args)
{
    char name[LINE_SIZE + 16];

    com_name(name, cmd);
    if (bdos_call2(0x4B, (uint64_t)name, (uint64_t)args) == 0) return 0;
    if (*last_part(name) == 0 || last_part(name) != name)
        return -1;                      // Pfad war angegeben

    copy(name, "a:\\dos\\");
    com_name(name + length(name), cmd);
    return bdos_call2(0x4B, (uint64_t)name, (uint64_t)args) == 0 ? 0 : -1;
}

// Kommandointerpreter: kennt nur das BDOS, nicht das BIOS
uint64_t main(void)
{
    uint8_t buf[2 + LINE_SIZE];
    char cmd[LINE_SIZE];

    for (;;) {
        out_path(0);
        out(">");
        buf[0] = LINE_SIZE;
        bdos_call(0x0A, (uint64_t)buf);
        const char *args = word(cmd, (const char *)&buf[2]);

        // "cd.." und "cd\dos" gehen auch ohne Leerzeichen
        if ((cmd[0] | 0x20) == 'c' && (cmd[1] | 0x20) == 'd'
            && (cmd[2] == '.' || cmd[2] == '\\')) {
            cd(&cmd[2]);
            continue;
        }

        if (*cmd == 0) {
            continue;                   // leere Zeile
        } else if (equal(cmd, "exit")) {
            return 0;
        } else if (equal(cmd, "ver")) {
            out(OS_NAME " " OS_VERSION "\r\n");
        } else if (equal(cmd, "echo")) {
            out(args);
            out("\r\n");
        } else if (equal(cmd, "dir")) {
            dir(args);
        } else if (equal(cmd, "type")) {
            type(args);
        } else if (equal(cmd, "copy")) {
            copy_command(args);
        } else if (equal(cmd, "del") || equal(cmd, "erase")) {
            del(args);
        } else if (equal(cmd, "md") || equal(cmd, "mkdir")) {
            dir_command(0x39, args);
        } else if (equal(cmd, "rd") || equal(cmd, "rmdir")) {
            dir_command(0x3A, args);
        } else if (equal(cmd, "ren") || equal(cmd, "rename")) {
            ren(args);
        } else if (equal(cmd, "move")) {
            move(args);
        } else if (equal(cmd, "cd") || equal(cmd, "chdir")) {
            cd(args);
        } else if (drive_name(cmd)) {
            if (bdos_call(0x0E, drive_name(cmd) - 1) != 0)
                out("Ungültiges Laufwerk\r\n");
        } else {
            if (run(cmd, args) != 0) {
                out("Unbekannter Befehl: ");
                out(cmd);
                out("\r\n");
            }
        }
    }
}
