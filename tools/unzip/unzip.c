// Retro-DOS
// unzip.c: unpack ZIP archives
//
// unzip [-ltponjq] archive [file ...] [-d directory]

#include <dir.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "bdos.h"
#include "names.h"
#include "pack.h"
#include "zip.h"

static struct zip z;
static int list = 0, test = 0, to_stdout = 0, junk = 0, quiet = 0, failed = 0;
static int overwrite = 0;               // 1 = always, -1 = never, 0 = ask
static uint8_t buffer[65536];

static int usage(void)
{
    fprintf(stderr,
        "Aufruf: unzip [-ltponjq] Archiv [Datei ...] [-d Verzeichnis]\n"
        "  -l  Inhalt zeigen         -t  nur prüfen\n"
        "  -p  auf die Ausgabe       -d  in dieses Verzeichnis auspacken\n"
        "  -o  immer überschreiben   -n  nie überschreiben\n"
        "  -j  ohne Verzeichnisse    -q  nichts anzeigen\n");
    return 2;
}

static void complain(const char *name, const char *text)
{
    fflush(stdout);
    fprintf(stderr, "unzip: %s: %s\n", name, text);
    failed = 1;
}

static int is_directory(const struct zip_entry *e)
{
    size_t n = strlen(e->name);
    return n > 0 && (e->name[n - 1] == '/' || e->name[n - 1] == '\\');
}

// Unpack and check an entry, out = -1 only checks
static int expand(int in, int out, const struct zip_entry *e)
{
    const struct pack_format *format = 0;
    switch (e->method) {
        case ZIP_STORED:                         break;
        case ZIP_DEFLATE: format = &pack_deflate; break;
        case ZIP_BZIP2:   format = &pack_bzip2;   break;
        case ZIP_XZ:      format = &pack_xz;      break;
        default:          return PACK_UNKNOWN;
    }
    int64_t start = zip_data(in, e), n, size = 0;
    if (start < 0) return PACK_DAMAGED;
    bdos_call3(0x42, in, start, SEEK_FROM_START);
    struct pack_file *p = pack_reader_part(in, format, e->packed);
    if (!p) return PACK_MEMORY;

    uint32_t crc = crc32(0, 0, 0);
    int error = 0;
    while (!error && (n = pack_read(p, buffer, sizeof buffer)) != 0) {
        if (n < 0) {
            error = n;
            break;
        }
        crc   = crc32(crc, buffer, n);
        size += n;
        if (size > e->size) error = PACK_DAMAGED;
        else if (out >= 0 && (int64_t)bdos_call3(0x40, out, (uint64_t)buffer, n)
                             != n)
            error = PACK_FULL;
    }
    pack_finish(p);
    if (!error && (crc != e->crc || size != e->size)) error = PACK_DAMAGED;
    return error;
}

// 1 = write the file
static int may_write(const char *path)
{
    if (overwrite > 0 || access(path, 0) != 0) return 1;
    if (overwrite < 0) return 0;
    fflush(stdout);
    fprintf(stderr, "%s gibt es schon, überschreiben "
                    "(J = ja, N = nein, A = alle, K = keine)? ", path);
    int c = bdos_call(0x08, 0);
    fprintf(stderr, "%c\n", c >= ' ' ? c : ' ');
    if (c == 'a' || c == 'A') overwrite = 1;
    if (c == 'k' || c == 'K') overwrite = -1;
    return c == 'j' || c == 'J' || overwrite > 0;
}

static int extract(int in, const struct zip_entry *e, const char *path)
{
    if (is_directory(e)) {
        if (junk) return 0;
        make_parents(path);
        mkdir(path);
        if (access(path, 0) != 0) complain(path, "lässt sich nicht anlegen");
        return 0;
    }
    make_parents(path);
    if (!may_write(path)) return 0;
    int64_t out = bdos_call2(0x3C, (uint64_t)path, 0);
    if (out < 0) {
        complain(path, out == ERR_ACCESS ? "Zugriff verweigert"
                                         : "lässt sich nicht anlegen");
        return 0;
    }
    if (!quiet) printf("  %s\n", path);
    int error = expand(in, out, e);
    bdos_call3(0x57, out, e->date, e->time);
    if ((int64_t)bdos_call(0x3E, out) < 0 && !error) error = PACK_WRITE;
    if (error) {
        remove(path);                           // leave nothing half-finished
                                                // behind
        complain(path, pack_error(error));
        return error;
    }
    int attr = e->attr & (FA_RDONLY | FA_HIDDEN | FA_SYSTEM);
    if (attr) setattr(path, attr | FA_ARCH);
    return 0;
}

static void show_list(char **names)
{
    uint64_t size = 0, packed = 0;
    int count = 0;
    printf("      Größe    Gepackt       Datum   Zeit  Name\n");
    for (int i = 0; i < z.count; i++) {
        const struct zip_entry *e = &z.list[i];
        char name[PATH_SIZE];
        int any = !*names;
        if (name_from_archive(name, sizeof name, e->name,
                              e->flags & ZIP_UTF8 ? 1 : -1) != 0)
            snprintf(name, sizeof name, "(ungültiger Name)");
        for (char **n = names; *n; n++) any |= name_matches(*n, name);
        if (!any) continue;
        printf("%11u%11u  %02d.%02d.%04d  %02d:%02d  %s%s\n", e->size, e->packed,
               e->date & 31, e->date >> 5 & 15, (e->date >> 9) + 1980,
               e->time >> 11, e->time >> 5 & 63, name,
               is_directory(e) ? "\\" : "");
        size   += e->size;
        packed += e->packed;
        count++;
    }
    printf("%11lu%11lu  %d %s\n", size, packed, count,
           count == 1 ? "Eintrag" : "Einträge");
}

int main(int argc, char **argv)
{
    static char *names[70];
    char archive[PATH_SIZE], path[2 * PATH_SIZE] = "", *local;
    const char *given = 0;
    int count = 0, matched = 0, error = 0;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') {
            if (!given) given = argv[i];
            else        names[count++] = argv[i];
            continue;
        }
        for (const char *o = argv[i] + 1; *o; o++)
            switch (*o) {
                case 'l': case 'v': list = 1; break;
                case 't': test = 1;           break;
                case 'p': to_stdout = 1;      break;
                case 'o': overwrite = 1;      break;
                case 'n': overwrite = -1;     break;
                case 'j': junk = 1;           break;
                case 'q': quiet = 1;          break;
                case 'd':
                    if (o[1] || i + 1 >= argc) return usage();
                    snprintf(path, PATH_SIZE - 2, "%s", argv[++i]);
                    o = "d";
                    break;
                default: return usage();
            }
    }
    if (!given || strlen(given) > PATH_SIZE - 8) return usage();
    strcpy(archive, given);
    if (access(archive, 0) != 0 && !strchr(name_last(archive), '.'))
        strcat(archive, ".zip");

    int64_t in = bdos_call2(0x3D, (uint64_t)archive, OPEN_READ);
    if (in < 0) {
        complain(archive, "lässt sich nicht öffnen");
        return 2;
    }
    int r = zip_read(in, &z);
    if (r) {
        complain(archive, zip_error(r));
        return 2;
    }
    if (list) {
        show_list(names);
        return 0;
    }

    int length = strlen(path);
    if (length && path[length - 1] != '\\' && path[length - 1] != '/'
        && path[length - 1] != ':')
        strcpy(path + length, "\\");
    local = path + strlen(path);
    pack_catch_break();

    for (int i = 0; i < z.count && !pack_break(); i++) {
        const struct zip_entry *e = &z.list[i];
        if (name_from_archive(local, path + PATH_SIZE - local, e->name,
                              e->flags & ZIP_UTF8 ? 1 : -1) != 0) {
            complain(e->name, "Name nicht erlaubt, übersprungen");
            continue;
        }
        int any = count == 0;
        for (char **n = names; *n; n++) any |= name_matches(*n, local);
        if (!any) continue;
        matched++;
        if (e->flags & ZIP_ENCRYPTED) {
            complain(local, "ist verschlüsselt, übersprungen");
            continue;
        }
        if (test || to_stdout) {
            if (is_directory(e)) continue;
            error = expand(in, test ? -1 : HANDLE_OUT, e);
            if (error)               complain(local, pack_error(error));
            else if (test && !quiet) printf("  %s: in Ordnung\n", local);
        } else {
            if (junk) memmove(local, name_last(local),
                              strlen(name_last(local)) + 1);
            error = extract(in, e, path);
        }
        // A damaged file does not stop the others
        if (error == PACK_FULL || error == PACK_BREAK) break;
    }
    bdos_call(0x3E, in);
    if (pack_break()) return EXIT_BREAK;
    if (matched == 0) {
        if (count) complain(archive, "keine passende Datei gefunden");
        return count ? 1 : 0;
    }
    if (test && !failed && !quiet) printf("Keine Fehler gefunden.\n");
    return failed;
}
