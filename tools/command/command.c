// Retro-DOS
// command.c

#include <stdint.h>
#include "bdos.h"

#define OS_NAME "Retro DOS"
#define OS_VERSION "0.1"

#define LINE_SIZE 255           // Zeile mit Ende-Null, mehr kann 0Ah nicht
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

// Wurde Strg-C gedrückt? Bleibt so, bis die Hauptschleife es erledigt
static int break_pressed(void)
{
    return bdos_call(0x33, BREAK_QUERY) != 0;
}

// ---- Farben ----

// Nummern wie beim PC: 0 bis 15, Hintergrund * 16 + Vordergrund.
// -1 = Grundfarbe, die kennt nur das BIOS oder das Terminal
static int color = -1;

#define COLOR_DIR "\x1b[1;36m"          // hellcyan
#define COLOR_COM "\x1b[1;32m"          // hellgrün
#define COLOR_BAT "\x1b[1;33m"          // gelb

// Geht die Ausgabe auf den Bildschirm? In Dateien und Pipes gehören
// keine Farbcodes
static int is_console(void)
{
    return bdos_call(0x44, HANDLE_OUT) == 1;
}

static void out_color(int c, int bright, int dark)
{
    static const char ansi[] = "04261537";      // PC-Farbe -> ANSI-Farbe
    int base = c & 8 ? bright : dark;
    if (base >= 100) bdos_call(0x02, '1');
    bdos_call(0x02, '0' + base / 10 % 10);
    bdos_call(0x02, ansi[c & 7]);
}

// zurück zur Farbe von color
static void normal_color(void)
{
    if (!is_console()) return;
    out("\x1b[0");
    if (color >= 0) {
        out(";");
        out_color(color & 15, 90, 30);
        out(";");
        out_color(color >> 4, 100, 40);
    }
    out("m");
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

static const char *extension(const char *path);

// Name in der Farbe seiner Art, /w zeigt Verzeichnisse in [ ]
static void dir_name(const struct find_data *f, int colors, int brackets)
{
    const char *c = "";
    if (f->attr & FILE_DIR)                     c = COLOR_DIR;
    else if (equal(extension(f->name), ".com")) c = COLOR_COM;
    else if (equal(extension(f->name), ".bat")) c = COLOR_BAT;

    brackets = brackets && (f->attr & FILE_DIR);
    if (colors) out(c);
    if (brackets) out("[");
    out(f->name);
    if (brackets) out("]");
    if (colors && *c) normal_color();
}

// eine Zeile: Datum, Uhrzeit, Größe, (kurzer Name,) Name
static void dir_line(const struct find_data *f, int show_short, int colors)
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
    dir_name(f, colors, 0);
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

    int colors = is_console();
    unsigned files = 0, dirs = 0;
    uint64_t bytes = 0;
    for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f)) {
        if (break_pressed()) {
            out("\r\n");
            return;
        }
        if (!visible(&f)) continue;
        if (f.attr & FILE_DIR) {
            dirs++;
        } else {
            files++;
            bytes += f.size;
        }
        if (!wide) {
            dir_line(&f, show_short, colors);
            continue;
        }
        dir_name(&f, colors, 1);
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
        case ERR_BREAK:    out("Abgebrochen\r\n");                break;
        case ERR_EXISTS:   out("Name ist schon vergeben\r\n");    break;
        case ERR_NOT_EMPTY: out("Verzeichnis ist nicht leer\r\n"); break;
        case ERR_FORMAT:
            out("Kein Programm für Retro-DOS oder beschädigt\r\n");
            break;
        case ERR_VERSION:
            out("Das Programm braucht ein neueres Retro-DOS\r\n");
            break;
        case ERR_MEMORY:   out("Zu wenig Speicher\r\n");          break;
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
    while (!done && !break_pressed()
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
    int64_t target = bdos_call2(0x3C, (uint64_t)to, 0);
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
        if (break_pressed()) break;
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
        if (break_pressed()) break;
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

// ---- Datum und Uhrzeit ----

// Zahl lesen und hinter ihr weitermachen, -1 = keine Zahl
static int number(const char **s)
{
    int n = 0;
    if (**s < '0' || **s > '9') return -1;
    for (; **s >= '0' && **s <= '9'; (*s)++)
        if (n < 100000) n = n * 10 + **s - '0';
    return n;
}

// Zahlen mit Trennzeichen dazwischen lesen, "29.12.2026" oder "15:36".
// Liefert ihre Anzahl, 0 = falsch geschrieben
static int numbers(const char *s, const char *separators, int *value, int max)
{
    for (int n = 0; n < max; ) {
        if ((value[n++] = number(&s)) < 0) return 0;
        while (*s == ' ') s++;
        if (*s == 0) return n;

        const char *sep = separators;
        while (*sep && *sep != *s) sep++;
        if (*sep == 0) return 0;
        s++;
    }
    return 0;
}

static int parse_date(const char *s, struct date_time *t)
{
    int v[3];
    if (numbers(s, ".-/", v, 3) != 3) return ERR_INVALID;
    if (v[2] < 80)       v[2] += 2000;      // 26 -> 2026
    else if (v[2] < 100) v[2] += 1900;      // 95 -> 1995
    if (v[0] > 31 || v[1] > 12 || v[2] > 2099) return ERR_INVALID;
    t->day   = v[0];
    t->month = v[1];
    t->year  = v[2];
    return bdos_call(0x2B, (uint64_t)t);
}

static int parse_time(const char *s, struct date_time *t)
{
    int v[4] = { 0, 0, 0, 0 };
    int n = numbers(s, ":.,", v, 4);
    if (n < 2) return ERR_INVALID;
    for (int i = 0; i < 4; i++)
        if (v[i] > 99) return ERR_INVALID;
    t->hour      = v[0];
    t->minute    = v[1];
    t->second    = v[2];
    t->hundredth = v[3];
    return bdos_call(0x2D, (uint64_t)t);
}

static void out_date(const struct date_time *t)
{
    static const char days[7][3] = { "So", "Mo", "Di", "Mi", "Do", "Fr", "Sa" };
    out(days[t->weekday]);  out(", ");
    out_2(t->day);          out(".");
    out_2(t->month);        out(".");
    out_2(t->year / 100);
    out_2(t->year % 100);
}

static void out_time(const struct date_time *t)
{
    out_2(t->hour);         out(":");
    out_2(t->minute);       out(":");
    out_2(t->second);       out(",");
    out_2(t->hundredth);
}

// date und time: ohne Angabe anzeigen und nachfragen, Enter ändert nichts
static void date_time_command(const char *args, int is_date)
{
    uint8_t buf[2 + 32];
    struct date_time t;

    bdos_call(is_date ? 0x2A : 0x2C, (uint64_t)&t);
    if (*args == 0) {
        out(is_date ? "Aktuelles Datum: " : "Aktuelle Uhrzeit: ");
        if (is_date) out_date(&t);
        else         out_time(&t);
        out("\r\n");
    }
    for (;;) {
        if (*args == 0) {
            out(is_date ? "Neues Datum (TT.MM.JJJJ): "
                        : "Neue Uhrzeit (HH:MM:SS): ");
            buf[0] = 32;
            bdos_call(0x0A, (uint64_t)buf);
            args = (const char *)&buf[2];
            while (*args == ' ') args++;
            if (*args == 0) return;
        }
        if ((is_date ? parse_date(args, &t) : parse_time(args, &t)) == 0)
            return;
        out(is_date ? "Ungültiges Datum\r\n" : "Ungültige Uhrzeit\r\n");
        args = "";
    }
}

// ---- Umgebungsvariablen ----

static char env[ENV_SIZE];              // Aufbau siehe bdos.h

static char upper(char c)
{
    return c >= 'a' && c <= 'z' ? c - ('a' - 'A') : c;
}

// Eintrag "NAME=..." suchen, 0 = gibt es nicht
static char *find_env(const char *name)
{
    for (char *p = env; *p; p += length(p) + 1) {
        int i = 0;
        while (name[i] && p[i] == upper(name[i])) i++;
        if (name[i] == 0 && p[i] == '=') return p;
    }
    return 0;
}

static const char *get_env(const char *name)
{
    char *p = find_env(name);
    return p ? p + length(name) + 1 : 0;
}

// Variable setzen, ein leerer Wert löscht sie
static void set_env(const char *name, const char *value)
{
    int used = 0;
    while (env[used]) used += length(&env[used]) + 1;

    char *old = find_env(name);
    int old_size = old ? length(old) + 1 : 0;
    int new_size = *value ? length(name) + 1 + length(value) + 1 : 0;
    if (used - old_size + new_size + 1 > ENV_SIZE - PATH_SIZE - 4) {
        out("Kein Platz mehr für Umgebungsvariablen\r\n");
        return;
    }
    if (old) {                          // die folgenden rücken auf
        for (char *p = old; p + old_size <= env + used; p++)
            *p = p[old_size];
        used -= old_size;
    }
    if (*value) {
        char *p = env + used;
        while (*name) *p++ = upper(*name++);
        *p++ = '=';
        copy(p, value);
        p[length(value) + 1] = 0;       // Ende der Liste
    }
}

static void set(const char *args)
{
    char name[LINE_SIZE];
    int n = 0;

    if (*args == 0) {
        for (const char *p = env; *p; p += length(p) + 1) {
            out(p);
            out("\r\n");
        }
        return;
    }
    while (args[n] && args[n] != '=') {
        name[n] = args[n];
        n++;
    }
    const char *value = &args[n];
    while (n > 0 && name[n - 1] == ' ') n--;
    name[n] = 0;
    if (n == 0 || *value == 0) {
        out("Syntaxfehler\r\n");
        return;
    }
    set_env(name, value + 1);
}

static void path(const char *args)
{
    while (*args == ' ' || *args == '=') args++;
    if (*args) {
        set_env("PATH", equal(args, ";") ? "" : args);
        return;
    }
    const char *value = get_env("PATH");
    out(value ? "PATH=" : "Kein Suchpfad");
    out(value ? value : "");
    out("\r\n");
}

// Eingabeaufforderung nach der Variablen PROMPT
static void prompt(void)
{
    struct date_time t;
    const char *s = get_env("PROMPT");

    for (s = s ? s : "$p$g"; *s; s++) {
        if (*s != '$') {
            bdos_call(0x02, *s);
            continue;
        }
        if (*++s == 0) return;
        bdos_call(0x2A, (uint64_t)&t);
        switch (upper(*s)) {
            case 'P': out_path(0);                              break;
            case 'N': bdos_call(0x02, 'A' + bdos_call(0x19, 0)); break;
            case 'G': out(">");                                 break;
            case 'L': out("<");                                 break;
            case 'B': out("|");                                 break;
            case 'Q': out("=");                                 break;
            case '$': out("$");                                 break;
            case '_': out("\r\n");                              break;
            case 'H': out("\b \b");                             break;
            case 'D': out_date(&t);                             break;
            case 'T': out_time(&t);                             break;
            case 'E': out("\x1b");                               break;
            case 'V': out(OS_NAME " " OS_VERSION);              break;
        }
    }
}

// ---- Batch-Dateien ----

#define MAX_BATCH 8                     // so tief darf call schachteln

static int echo_on = 1;                 // Befehle vor dem Ausführen zeigen
static int echo_before;                 // so war es vor der Batch-Datei
static int calling = 0;                 // gerade läuft ein call

// Die Datei ist nur offen, während eine Zeile gelesen wird. So darf ein
// Befehl darin auch die Batch-Datei selbst ändern, wie bei DOS
static struct batch {
    char     path[PATH_SIZE];           // vollständig, cd stört also nicht
    uint32_t pos;                       // hier beginnt die nächste Zeile
    char     name[LINE_SIZE];           // %0, wie eingetippt
    char     args[LINE_SIZE];           // daraus kommen %1 bis %9
    int      shift;                     // so oft wurde verschoben
} batches[MAX_BATCH];
static int batch_count = 0;             // die letzte läuft gerade, 0 = keine

static struct batch *current_batch(void)
{
    return &batches[batch_count - 1];
}

static void start_batch(const char *path, const char *name, const char *args)
{
    if (batch_count == 0) {
        echo_before = echo_on;
        batch_count = 1;
    } else if (calling) {               // danach geht es hier weiter
        if (batch_count == MAX_BATCH) {
            out("Zu viele verschachtelte Batch-Dateien\r\n");
            return;
        }
        batch_count++;
    }                                   // sonst endet die alte damit
    struct batch *b = current_batch();
    copy(b->path, path);
    copy(b->name, name);
    copy(b->args, args);
    b->pos = 0;
    b->shift = 0;
}

static void end_batch(void)
{
    if (--batch_count == 0) echo_on = echo_before;
}

// nächste Zeile lesen, zu lange werden abgeschnitten. 0 = Ende
static int batch_line(char *line)
{
    struct batch *b = current_batch();
    char buf[128];
    int n = 0, any = 0, done = 0;
    int64_t got;

    int64_t handle = bdos_call2(0x3D, (uint64_t)b->path, OPEN_READ);
    if (handle < 0) {
        out("Batch-Datei fehlt\r\n");
        return 0;
    }
    bdos_call3(0x42, handle, b->pos, SEEK_FROM_START);
    while (!done && (got = bdos_call3(0x3F, handle, (uint64_t)buf,
                                      sizeof buf)) > 0) {
        for (int i = 0; i < got && !done; i++) {
            if (buf[i] == 0x1A) {       // Strg-Z, hier nicht weiterlesen
                done = 1;
                break;
            }
            any = 1;
            b->pos++;
            if (buf[i] == '\n')
                done = 1;
            else if (buf[i] != '\r' && n < LINE_SIZE - 1)
                line[n++] = buf[i] == '\t' ? ' ' : buf[i];
        }
    }
    bdos_call(0x3E, handle);
    line[n] = 0;
    return any;
}

// Bis zu einem Leerzeichen oder zu stop kopieren. Anders als bei word()
// bleiben Anführungszeichen stehen
static const char *raw_word(char *dst, const char *s, char stop)
{
    int quoted = 0;
    while (*s && (quoted || (*s != ' ' && *s != stop))) {
        if (*s == '"') quoted = !quoted;
        *dst++ = *s++;
    }
    *dst = 0;
    while (*s == ' ') s++;
    return s;
}

// Parameter %0 bis %9 der laufenden Batch-Datei, "" = nicht angegeben
static void parameter(char *dst, int nr)
{
    const struct batch *b = current_batch();
    const char *s = b->args;

    copy(dst, b->name);
    for (nr += b->shift; nr > 0; nr--)
        s = raw_word(dst, s, 0);
}

// %1, %NAME% und %% ersetzen
static void expand(char *dst, const char *src)
{
    char word[LINE_SIZE];
    int n = 0;

    while (*src) {
        const char *value = word;
        word[0] = *src;
        word[1] = 0;
        if (*src++ == '%') {
            if (*src == '%') {
                src++;
            } else if (*src >= '0' && *src <= '9') {
                parameter(word, *src++ - '0');
            } else {
                int len = 0;
                while (src[len] && src[len] != '%') len++;
                if (src[len]) {         // sonst nur ein einzelnes %
                    for (int i = 0; i < len; i++) word[i] = src[i];
                    word[len] = 0;
                    value = get_env(word);
                    if (!value) value = "";
                    src += len + 1;
                }
            }
        }
        while (*value && n < LINE_SIZE - 1) dst[n++] = *value++;
    }
    dst[n] = 0;
}

// zur Zeile ":marke" springen
static void goto_label(const char *args)
{
    char label[LINE_SIZE], line[LINE_SIZE], found[LINE_SIZE];

    if (batch_count == 0) return;
    word(label, *args == ':' ? args + 1 : args);
    current_batch()->pos = 0;
    while (label[0] && !break_pressed() && batch_line(line)) {
        const char *s = line;
        while (*s == ' ') s++;
        if (*s != ':') continue;
        word(found, s + 1);
        if (equal(found, label)) return;
    }
    if (break_pressed()) return;
    out("Marke nicht gefunden\r\n");
    end_batch();
}

// ---- Programme und Befehle ----

// Endung eines Namens, "" = keine
static const char *extension(const char *path)
{
    const char *dot = "";
    for (; *path; path++) {
        if (*path == '.') dot = path;
        if (is_separator(*path)) dot = "";
    }
    return dot;
}

// Programm oder Batch-Datei in einem Verzeichnis suchen und starten,
// 0 = gefunden. Ohne Endung zuerst .com, dann .bat
static int run_in(const char *dir, const char *cmd, const char *args)
{
    static const char endings[2][5] = { ".com", ".bat" };
    char name[2 * LINE_SIZE + 8], full[PATH_SIZE];

    for (int i = 0; i < 2; i++) {
        copy(name, dir);
        copy(name + length(name), cmd);
        if (*extension(cmd) == 0)
            copy(name + length(name), endings[i]);
        else if (!equal(extension(cmd), endings[i]))
            continue;

        int64_t attr = bdos_call(0x43, (uint64_t)name);
        if (attr < 0 || (attr & FILE_DIR)) continue;
        if (i == 0) {
            int64_t error = bdos_call3(0x4B, (uint64_t)name, (uint64_t)args,
                                       (uint64_t)env);
            if (error) out_error(error);
            return 0;
        }
        if (bdos_call2(0x60, (uint64_t)name, (uint64_t)full) != 0)
            return -1;
        start_batch(full, cmd, args);
        return 0;
    }
    return -1;
}

// erst wie angegeben suchen, also im aktuellen Verzeichnis, dann in
// allen Verzeichnissen aus PATH, "a:\dos;a:\spiele"
static int run(char *cmd, const char *args)
{
    char dir[LINE_SIZE + 1];

    if (run_in("", cmd, args) == 0) return 0;
    if (last_part(cmd) != cmd) return -1;       // Pfad war angegeben

    const char *s = get_env("PATH");
    while (s && *s) {
        int n = 0;
        for (; *s && *s != ';'; s++)
            if (n < LINE_SIZE - 1) dir[n++] = *s;
        if (*s) s++;
        if (n == 0) continue;
        if (!is_separator(dir[n - 1]) && dir[n - 1] != ':') dir[n++] = '\\';
        dir[n] = 0;
        if (run_in(dir, cmd, args) == 0) return 0;
    }
    return -1;
}

static void echo(const char *args)
{
    if (equal(args, "on")) {
        echo_on = 1;
    } else if (equal(args, "off")) {
        echo_on = 0;
    } else {
        if (*args) out(args);
        else       out(echo_on ? "ECHO ist eingeschaltet (on)"
                               : "ECHO ist ausgeschaltet (off)");
        out("\r\n");
    }
}

static void pause(void)
{
    out("Weiter mit beliebiger Taste . . . ");
    bdos_call(0x08, 0);
    out("\r\n");
}

static void cls(void)
{
    if (!is_console()) return;
    normal_color();
    out("\x1b[2J\x1b[H");               // alles löschen, nach links oben
}

static int hex_digit(char c)
{
    c = upper(c);
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// color 1f: Hintergrund 1 (blau), Schrift f (weiß)
static void color_command(const char *args)
{
    if (*args == 0) {
        color = -1;
    } else {
        int b = hex_digit(args[0]);
        int f = b < 0 ? -1 : hex_digit(args[1]);
        if (f < 0 || (args[2] && args[2] != ' ') || f == b) {
            out("Aufruf: color [HV]  (H = Hintergrund, V = Schrift)\r\n"
                "  0 Schwarz  1 Blau      2 Grün      3 Cyan\r\n"
                "  4 Rot      5 Magenta   6 Braun     7 Hellgrau\r\n"
                "  8 Grau     9 Hellblau  a Hellgrün  b Hellcyan\r\n"
                "  c Hellrot  d Rosa      e Gelb      f Weiß\r\n");
            return;
        }
        color = b << 4 | f;
    }
    normal_color();
}

static int run_line(const char *line);

// if [not] errorlevel 1 | exist Datei | a==b  Befehl
static int if_command(const char *args)
{
    char left[LINE_SIZE], right[LINE_SIZE];
    struct find_data f;
    int not = 0, result;

    const char *rest = word(left, args);
    if (equal(left, "not")) {
        not = 1;
        args = rest;
        rest = word(left, args);
    }
    if (equal(left, "errorlevel")) {
        int level = number(&rest);
        if (level < 0) rest = "";
        result = (int)(bdos_call(0x4D, 0) & 0xFF) >= level;
        while (*rest == ' ') rest++;
    } else if (equal(left, "exist")) {
        rest = word(left, rest);
        result = find_first(left, &f) == 0;
    } else {
        rest = raw_word(left, args, '=');
        if (rest[0] == '=' && rest[1] == '=') {
            rest += 2;
            while (*rest == ' ') rest++;
            rest = raw_word(right, rest, 0);
        } else {
            rest = "";
        }
        result = 1;                     // hier zählt Groß und Klein
        for (int i = 0; *rest && result; i++) {
            result = left[i] == right[i];
            if (left[i] == 0) break;
        }
    }
    if (*rest == 0) {
        out("Syntaxfehler\r\n");
        return 0;
    }
    return result != not ? run_line(rest) : 0;
}

// eine Zeile ausführen, 1 = COMMAND.COM beenden
static int execute(const char *line)
{
    char cmd[LINE_SIZE];

    while (*line == ' ') line++;
    const char *args = word(cmd, line);

    // "cd.." und "cd\dos" gehen auch ohne Leerzeichen
    if ((cmd[0] | 0x20) == 'c' && (cmd[1] | 0x20) == 'd'
        && (cmd[2] == '.' || cmd[2] == '\\')) {
        cd(&cmd[2]);
        return 0;
    }
    // "echo." gibt eine Leerzeile aus, "echo.on" das Wort.
    // "path=..." geht auch ohne Leerzeichen
    if (length(cmd) > 4 && (cmd[4] == '.' || cmd[4] == '=')) {
        char c = cmd[4];
        cmd[4] = 0;
        if (c == '.' && equal(cmd, "echo")) {
            out(line + 5);
            out("\r\n");
            return 0;
        }
        if (c == '=' && equal(cmd, "path")) {
            path(line[5] ? line + 5 : ";");
            return 0;
        }
        cmd[4] = c;
    }

    if (*cmd == 0 || *cmd == ':') {
        ;                               // leere Zeile oder Marke
    } else if (equal(cmd, "exit")) {
        return 1;
    } else if (equal(cmd, "cls")) {
        cls();
    } else if (equal(cmd, "color")) {
        color_command(args);
    } else if (equal(cmd, "ver")) {
        out(OS_NAME " " OS_VERSION "\r\n");
    } else if (equal(cmd, "echo")) {
        echo(args);
    } else if (equal(cmd, "rem")) {
        ;                               // Bemerkung
    } else if (equal(cmd, "pause")) {
        pause();
    } else if (equal(cmd, "set")) {
        set(args);
    } else if (equal(cmd, "path")) {
        path(args);
    } else if (equal(cmd, "prompt")) {
        set_env("PROMPT", args);
    } else if (equal(cmd, "if")) {
        return if_command(args);
    } else if (equal(cmd, "goto")) {
        goto_label(args);
    } else if (equal(cmd, "call")) {
        calling = 1;
        int end = execute(args);
        calling = 0;
        return end;
    } else if (equal(cmd, "shift")) {
        if (batch_count > 0) current_batch()->shift++;
    } else if (equal(cmd, "date")) {
        date_time_command(args, 1);
    } else if (equal(cmd, "time")) {
        date_time_command(args, 0);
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
    } else if (run(cmd, args) != 0) {
        out("Unbekannter Befehl: ");
        out(cmd);
        out("\r\n");
    }
    return 0;
}

// ---- Umleitungen und Pipes ----

struct redirection {
    char in[LINE_SIZE], out[LINE_SIZE];     // "" = nicht umgeleitet
    int  append;                            // >> statt >
};

// Einen Befehl bis zum nächsten | aus der Zeile holen und die Umleitungen
// herausnehmen. 1 = es folgt noch einer, 0 = letzter, -1 = Syntaxfehler
static int split(const char **line, char *cmd, struct redirection *r)
{
    const char *s = *line;
    int n = 0, quoted = 0, special = 0, more = 0;

    r->in[0] = r->out[0] = 0;
    r->append = 0;
    while (*s && !more) {
        if (*s == '"') quoted = !quoted;
        if (quoted || (*s != '<' && *s != '>' && *s != '|')) {
            cmd[n++] = *s++;
            continue;
        }
        special = 1;
        char c = *s++;
        if (c == '|') {
            more = 1;
            continue;
        }
        if (c == '>') {
            r->append = *s == '>';
            if (*s == '>') s++;
        }
        char *name = c == '<' ? r->in : r->out;
        int len = 0, name_quoted = 0;
        while (*s == ' ') s++;
        for (; *s && (name_quoted || (*s != ' ' && *s != '<' && *s != '>'
                                      && *s != '|')); s++) {
            if (*s == '"') name_quoted = !name_quoted;
            else           name[len++] = *s;
        }
        name[len] = 0;
        if (len == 0) return -1;
    }
    while (special && n > 0 && cmd[n - 1] == ' ') n--;  // "echo a > b"
    cmd[n] = 0;
    *line = s;
    return more;
}

// Zwischendatei für eine Pipe anlegen, liefert ihr Handle
static int64_t create_pipe(char *name)
{
    const char *dir = get_env("TEMP");
    copy(name, dir ? dir : "a:\\");
    int n = length(name);
    if (!is_separator(name[n - 1]) && name[n - 1] != ':') name[n++] = '\\';
    copy(name + n, "pipe0.$$$");
    for (; name[n + 4] <= '9'; name[n + 4]++)       // die erste freie
        if ((int64_t)bdos_call(0x43, (uint64_t)name) < 0)
            return bdos_call2(0x3C, (uint64_t)name, FILE_HIDDEN);
    return ERR_TOO_MANY;
}

static int64_t open_output(const char *name, int append)
{
    if (append) {
        int64_t handle = bdos_call2(0x3D, (uint64_t)name, OPEN_WRITE);
        if (handle >= 0) bdos_call3(0x42, handle, 0, SEEK_FROM_END);
        if (handle != ERR_NOT_FOUND) return handle;
    }
    return bdos_call2(0x3C, (uint64_t)name, 0);
}

// Handle 0 oder 1 auf file legen, liefert die alte Zuordnung
static int64_t redirect(int64_t file, int nr)
{
    return file >= 0 ? (int64_t)bdos_call2(0x46, file, nr) : -1;
}

// wieder zurück und die Datei schließen
static int64_t restore(int64_t file, int nr, int64_t old)
{
    if (old >= 0) bdos_call2(0x46, old, nr);
    return file >= 0 ? (int64_t)bdos_call(0x3E, file) : 0;
}

// Einen Befehl mit seinen Umleitungen ausführen. from und to sind die
// Dateien der Pipes davor und dahinter, "" = keine
static int run_redirected(const char *cmd, const struct redirection *r,
                          const char *from, const char *to, int64_t pipe)
{
    int64_t in = -1, file = pipe, error = 0;
    int end = 0;

    if (r->in[0]) from = r->in;             // < und > gehen vor
    if (from[0]) {
        in = bdos_call2(0x3D, (uint64_t)from, OPEN_READ);
        if (in < 0) error = in;
    }
    if (error == 0 && r->out[0]) {
        if (to[0]) bdos_call(0x3E, pipe);   // die Pipe bleibt leer
        file = open_output(r->out, r->append);
        if (file < 0) error = file;
    }
    if (error == 0) {
        int64_t old_in  = redirect(in, HANDLE_IN);
        int64_t old_out = redirect(file, HANDLE_OUT);
        end = execute(cmd);
        error = restore(file, HANDLE_OUT, old_out);
        restore(in, HANDLE_IN, old_in);
    } else {
        restore(file, HANDLE_OUT, -1);
        restore(in, HANDLE_IN, -1);
    }
    if (error != 0) out_error(error);
    return end;
}

// Zeile mit Umleitungen ausführen. "a | b" schreibt wie bei DOS zuerst
// die ganze Ausgabe von a in eine Datei, die b dann liest
static int run_line(const char *line)
{
    char cmd[LINE_SIZE];
    char pipes[2][LINE_SIZE + 16];          // eine wird gelesen, eine gefüllt
    struct redirection r;
    int more = 1, end = 0;

    // Umleitungen hinter if gelten nur, wenn die Bedingung stimmt
    const char *args = word(cmd, line);
    if (equal(cmd, "if")) return if_command(args);
    if (equal(cmd, "rem") || *cmd == ':') return 0;

    pipes[0][0] = pipes[1][0] = 0;
    for (int nr = 0; more && !end && !break_pressed(); nr++) {
        char *from = pipes[nr % 2], *to = pipes[(nr + 1) % 2];
        int64_t pipe = -1;

        to[0] = 0;
        more = split(&line, cmd, &r);
        const char *first = cmd;
        while (*first == ' ') first++;
        if (more < 0 || (*first == 0 && (more || nr > 0))) {
            out("Syntaxfehler\r\n");
            more = 0;
        } else if (more && (pipe = create_pipe(to)) < 0) {
            out_error(pipe);
            to[0] = 0;
            more = 0;
        } else {
            end = run_redirected(cmd, &r, from, to, pipe);
        }
        if (from[0]) bdos_call(0x41, (uint64_t)from);
        from[0] = 0;
    }
    for (int i = 0; i < 2; i++)             // nach exit oder Strg-C
        if (pipes[i][0]) bdos_call(0x41, (uint64_t)pipes[i]);
    return end;
}

// Kommandointerpreter: kennt nur das BDOS, nicht das BIOS.
// Mit /p gestartet, führt er zuerst a:\autoexec.bat aus, mit /c nur den
// Befehl dahinter
uint64_t dos_main(const char *args, const char *own_env)
{
    uint8_t buf[2 + LINE_SIZE];
    char raw[LINE_SIZE], text[LINE_SIZE];

    bdos_call(0x33, BREAK_HANDLE);
    for (int i = 0; i < ENV_SIZE; i++)
        env[i] = own_env[i];
    if (!get_env("PATH")) set_env("PATH", "A:\\DOS");
    if (!get_env("COMSPEC")) set_env("COMSPEC", "A:\\DOS\\COMMAND.COM");

    if (equal(args, "/p")
        && (int64_t)bdos_call(0x43, (uint64_t)"a:\\autoexec.bat") >= 0)
        start_batch("a:\\autoexec.bat", "autoexec", "");

    int once = args[0] == '/' && upper(args[1]) == 'C'
               && (args[2] == ' ' || args[2] == 0);
    if (once) {
        const char *line = args + 2;
        while (*line == ' ') line++;
        expand(text, line);
        if (run_line(text)) return 0;
    }

    for (;;) {
        const char *line = text;

        if (once && batch_count == 0) return bdos_call(0x4D, 0);
        if (break_pressed()) {
            bdos_call(0x33, BREAK_CLEAR);
            if (batch_count > 0
                && ask("Batch-Datei abbrechen (J/N)? ") == 'j') {
                batch_count = 1;        // auch alle, die mit call warten
                end_batch();
            }
            continue;
        }
        if (batch_count > 0) {
            if (!batch_line(raw)) {
                end_batch();
                continue;
            }
            line = raw;
            while (*line == ' ') line++;
            if (*line == ':') continue;     // Marke
            int show = echo_on && *line != '@' && *line != 0;
            if (*line == '@') line++;       // diese Zeile nicht anzeigen
            expand(text, line);
            line = text;
            if (show) {
                prompt();
                out(line);
                out("\r\n");
            }
        } else {
            normal_color();             // falls ein Programm Farben ließ
            if (echo_on) prompt();
            buf[0] = LINE_SIZE;
            if ((int64_t)bdos_call(0x0A, (uint64_t)buf) == ERR_END)
                return 0;               // "command < datei" ist fertig
            line = (const char *)&buf[2];
        }
        if (run_line(line)) return 0;
    }
}
