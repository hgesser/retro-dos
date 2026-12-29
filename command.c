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

// Muster für dir vervollständigen: "" -> "*.*", "hello" -> "hello.*"
static void complete_pattern(char *pattern)
{
    char *p = pattern;
    if (p[0] && p[1] == ':') p += 2;
    if (*p == 0) {
        copy(p, "*.*");
        return;
    }
    while (*p && *p != '.') p++;
    if (*p == 0) copy(p, ".*");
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

static void dir(const char *args)
{
    char pattern[LINE_SIZE + 4];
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
    char letter[] = { 'A', 0 };             // vorerst ist A: das aktuelle
    if (pattern[0] && pattern[1] == ':')
        letter[0] = pattern[0] & ~0x20;     // Großbuchstabe
    struct drive_info drive;
    if (letter[0] < 'A' || letter[0] > 'Z'
        || bdos_call2(0x36, letter[0] - 'A' + 1, (uint64_t)&drive) != 0) {
        out("Ungültiges Laufwerk\r\n");
        return;
    }
    out(" Datenträger in Laufwerk ");
    out(letter);
    out(drive.label[0] ? ": ist " : ": hat keinen Namen");
    out(drive.label);
    out("\r\n Verzeichnis von ");
    out(letter);
    out(":\\\r\n\r\n");

    complete_pattern(pattern);
    struct find_data f;

    // Spaltenbreite für /w: der längste Name bestimmt sie
    int width = 16, columns = 1, column = 0;
    if (wide) {
        for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f))
            if (!(f.attr & FILE_HIDDEN) && wide_length(&f) + 2 > width)
                width = wide_length(&f) + 2;
        if (width < SCREEN_WIDTH)
            columns = SCREEN_WIDTH / width;
    }

    unsigned files = 0, dirs = 0;
    uint64_t bytes = 0;
    for (uint64_t r = find_first(pattern, &f); r == 0; r = find_next(&f)) {
        if (f.attr & FILE_HIDDEN) continue;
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

// Kommandointerpreter: kennt nur das BDOS, nicht das BIOS
uint64_t main(void)
{
    uint8_t buf[2 + LINE_SIZE];
    char cmd[LINE_SIZE];

    for (;;) {
        out("A>");
        buf[0] = LINE_SIZE;
        bdos_call(0x0A, (uint64_t)buf);
        const char *args = word(cmd, (const char *)&buf[2]);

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
        } else {
            char name[LINE_SIZE + 4];
            com_name(name, cmd);
            if (bdos_call2(0x4B, (uint64_t)name, (uint64_t)args) != 0) {
                out("Unbekannter Befehl: ");
                out(cmd);
                out("\r\n");
            }
        }
    }
}
