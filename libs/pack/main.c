// Retro-DOS
// main.c: gemeinsames Hauptprogramm von gzip, bzip2 und xz
//
// Wie unter Unix ersetzt das Ergebnis die ursprüngliche Datei. Ohne Dateien
// wird gepackt, was über < oder | kommt

#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "names.h"
#include "pack.h"

static const struct pack_format *format;
static int expand = 0, to_stdout = 0, keep = 0, force = 0, test = 0;
static int verbose = 0, level = 0;
static uint8_t buffer[65536];

static int usage(void)
{
    fprintf(stderr,
            "Aufruf: %s [-cdfktv] [-1 bis -9] [Datei ...]\n"
            "  -d  entpacken          -c  auf die Ausgabe schreiben\n"
            "  -t  nur prüfen         -k  ursprüngliche Datei behalten\n"
            "  -f  überschreiben      -v  Ergebnis anzeigen\n"
            "  -1  schnell            -9  klein, üblich ist -%d\n",
            format->name, format->level);
    return 2;
}

static int complain(const char *name, const char *text)
{
    fprintf(stderr, "%s: %s: %s\n", format->name, name, text);
    return 1;
}

// Daten von in nach out. sizes: ursprüngliche und gepackte Größe
static int convert(int in, int out, const struct pack_info *info,
                   int64_t sizes[2])
{
    const struct pack_format *const known[] = { format, 0 };
    struct pack_file *from = expand ? pack_reader(in, known)
                                    : pack_reader_part(in, 0, INT64_MAX);
    struct pack_file *to = test ? 0 : pack_writer(out, expand ? 0 : format, info);
    int64_t n = 0;
    int error = !from || (!test && !to) ? PACK_MEMORY : 0;

    sizes[0] = 0;
    if (!error && expand && !pack_format_of(from)) error = PACK_DAMAGED;
    while (!error && (n = pack_read(from, buffer, sizeof buffer)) > 0) {
        sizes[0] += n;
        if (to) error = pack_write(to, buffer, n);
    }
    if (from) sizes[1] = pack_bytes(from);
    if (from) {
        int r = pack_finish(from);
        if (!error) error = r;
    }
    if (to) {
        // Bis zuletzt mitzählen, was wirklich geschrieben wurde
        int r = pack_finish(to);
        if (!error) error = r;
    }
    if (!expand && !error && !to_stdout)
        sizes[1] = (int64_t)bdos_call3(0x42, out, 0, SEEK_FROM_POS);
    return error;
}

static void show(const char *name, const int64_t sizes[2])
{
    int64_t tenths = sizes[0] ? 1000 - sizes[1] * 1000 / sizes[0] : 0;
    const char *sign = tenths < 0 ? "-" : "";
    if (tenths < 0) tenths = -tenths;
    fprintf(stderr, "%s: %ld -> %ld Bytes, %s%ld,%ld%% gespart\n", name,
            expand ? sizes[1] : sizes[0], expand ? sizes[0] : sizes[1],
            sign, tenths / 10, tenths % 10);
}

static int ends_with(const char *s, const char *end)
{
    size_t n = strlen(s), m = strlen(end);
    return n > m && stricmp(s + n - m, end) == 0;
}

// Name der neuen Datei, 0 = in Ordnung
static int new_name(const char *name, char *dst)
{
    size_t n = strlen(name);
    if (n + 5 > PATH_SIZE) return complain(name, "Name ist zu lang");
    strcpy(dst, name);
    if (!expand) {
        if (ends_with(name, format->suffix) || ends_with(name, format->tar_suffix))
            return complain(name, "ist schon gepackt");
        strcat(dst, format->suffix);
    } else if (ends_with(name, format->suffix)) {
        dst[n - strlen(format->suffix)] = 0;
    } else if (ends_with(name, format->tar_suffix)) {
        strcpy(dst + n - strlen(format->tar_suffix), ".tar");
    } else {
        return complain(name, "unbekannte Endung");
    }
    return 0;
}

static int may_overwrite(const char *name)
{
    if (force || access(name, 0) != 0) return 1;
    fprintf(stderr, "%s: %s gibt es schon, überschreiben (J/N)? ",
            format->name, name);
    int c = bdos_call(0x08, 0);
    fprintf(stderr, "%c\n", c >= ' ' ? c : ' ');
    return c == 'j' || c == 'J';
}

static int do_file(const struct found *f)
{
    char name[PATH_SIZE] = "";
    int64_t sizes[2];
    int out = HANDLE_OUT;

    if (!to_stdout && !test) {
        if (new_name(f->path, name) != 0) return 1;
        if (!may_overwrite(name)) return 1;
    }
    int in = (int64_t)bdos_call2(0x3D, (uint64_t)f->path, OPEN_READ);
    if (in < 0) return complain(f->path, "lässt sich nicht öffnen");
    if (name[0]) {
        out = (int64_t)bdos_call2(0x3C, (uint64_t)name, 0);
        if (out < 0) {
            bdos_call(0x3E, in);
            return complain(name, "lässt sich nicht anlegen");
        }
    }

    struct pack_info info = {
        .level = level, .size = f->size, .name = name_last(f->path),
        .time  = time_from_fat(f->date, f->time),
    };
    int error = convert(in, out, &info, sizes);
    bdos_call(0x3E, in);
    if (name[0]) {
        bdos_call3(0x57, out, f->date, f->time);
        if ((int64_t)bdos_call(0x3E, out) < 0 && !error) error = PACK_WRITE;
        // Erst wenn alles sicher geschrieben ist, darf das Original weg
        if (error)      remove(name);
        else if (!keep && remove(f->path) != 0)
            complain(f->path, "lässt sich nicht löschen");
    }
    if (error) return complain(f->path, pack_error(error));
    if (verbose && !to_stdout) show(f->path, sizes);
    else if (test && verbose == 0) fprintf(stderr, "%s: in Ordnung\n", f->path);
    return 0;
}

int pack_main(int argc, char **argv, const struct pack_format *f)
{
    struct names files = { 0 };
    int named = 0, failed = 0;
    format = f;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') continue;
        if (argv[i][1] == 0) return usage();
        for (const char *o = argv[i] + 1; *o; o++)
            switch (*o) {
                case 'c': to_stdout = 1;      break;
                case 'd': expand = 1;         break;
                case 'f': force = 1;          break;
                case 'k': keep = 1;           break;
                case 't': test = expand = 1;  break;
                case 'v': verbose = 1;        break;
                case 'z':                     break;
                default:
                    if (*o < '1' || *o > '9') return usage();
                    level = *o - '0';
            }
    }
    pack_catch_break();

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-') continue;
        named = 1;
        int n = names_find(&files, "", argv[i], 0);
        if (n < 0) return complain(argv[i], pack_error(PACK_MEMORY));
        if (n == 0) failed = complain(argv[i], "Datei nicht gefunden");
    }
    if (!named) {
        struct pack_info info = { .level = level };
        int64_t sizes[2];
        // Gepacktes auf dem Bildschirm oder von der Tastatur ist ein Versehen
        if (isatty(HANDLE_IN) || (!expand && isatty(HANDLE_OUT))) return usage();
        to_stdout = 1;
        int error = convert(HANDLE_IN, HANDLE_OUT, &info, sizes);
        return error ? complain("Eingabe", pack_error(error)) : 0;
    }
    if (to_stdout && !expand && isatty(HANDLE_OUT))
        return complain("Ausgabe", "Gepacktes gehört nicht auf den Bildschirm");

    for (int i = 0; i < files.count && !pack_break(); i++)
        failed |= do_file(&files.list[i]);
    return pack_break() ? EXIT_BREAK : failed;
}
