// Retro-DOS
// df.c: Größe und freien Platz der Laufwerke zeigen
//
// df [-h] [-k] [Laufwerk oder Datei ...]
//   -h = Größen mit K, M, G und T,   -k = in Blöcken zu 1024 Bytes

#include <stdio.h>
#include <string.h>
#include "bdos.h"

#define DRIVES 26

struct line {
    char place[48];                 // auf welchem Datenträger
    char total[24], used[24], free[24], percent[8];
    char drive[4];
};

static struct line lines[DRIVES + 1] = {
    { "Dateisystem", "", "Benutzt", "Verfügbar", "Verw%", "Lw." }
};
static int count = 1;
static int human = 0;

static void place_text(int drive, char *s, size_t size)
{
    struct drive_place p;
    size_t n = 0;
    s[0] = 0;
    if ((int64_t)bdos_call2(0x106, drive, (uint64_t)&p) != 0) return;
    if (p.type == PLACE_RAMDISK) {
        snprintf(s, size, "RAM-Disk");
        return;                     // hat immer nur eine
    }
    n = p.type == PLACE_SD
        ? snprintf(s, size, "SD-Karte")
        : snprintf(s, size, "USB-Gerät %u", p.device);
    if (p.slot)
        n += snprintf(s + n, size - n, ", Schacht %u", p.slot);
    if (p.partition)
        snprintf(s + n, size - n, ", Partition %u", p.partition);
}

// Wie bei Unix wird immer aufgerundet
static void size_text(uint64_t bytes, char *s, size_t size)
{
    uint64_t unit = 1024;
    if (!human) {
        snprintf(s, size, "%llu", (unsigned long long)((bytes + 1023) / 1024));
        return;
    }
    if (bytes < 1024) {
        snprintf(s, size, "%u", (unsigned)bytes);
        return;
    }
    const char *letter = "KMGT";
    while (letter[1] && (bytes + unit - 1) / unit >= 1024) {
        unit *= 1024;
        letter++;
    }
    uint64_t tenths = (bytes * 10 + unit - 1) / unit;
    if (tenths < 100)
        snprintf(s, size, "%u,%u%c", (unsigned)tenths / 10,
                 (unsigned)tenths % 10, *letter);
    else
        snprintf(s, size, "%u%c", (unsigned)((bytes + unit - 1) / unit),
                 *letter);
}

// drive: 1 = A:, liefert 0 = in Ordnung
static int add(int drive)
{
    struct drive_info info;
    if ((int64_t)bdos_call2(0x36, drive, (uint64_t)&info) < 0) return -1;

    struct line *l = &lines[count++];
    uint64_t used = info.total - info.free;
    place_text(drive, l->place, sizeof l->place);
    size_text(info.total, l->total, sizeof l->total);
    size_text(used,       l->used,  sizeof l->used);
    size_text(info.free,  l->free,  sizeof l->free);
    snprintf(l->percent, sizeof l->percent, "%u%%", info.total
             ? (unsigned)((used * 100 + info.total - 1) / info.total) : 0);
    snprintf(l->drive, sizeof l->drive, "%c:", 'A' + drive - 1);
    return 0;
}

static int max(int a, int b)
{
    return a > b ? a : b;
}

static void print_table(void)
{
    int place = 0, total = 0, used = 0, free = 0;
    for (int i = 0; i < count; i++) {
        place = max(place, strlen(lines[i].place));
        total = max(total, strlen(lines[i].total));
        used  = max(used,  strlen(lines[i].used));
        free  = max(free,  strlen(lines[i].free));
    }
    for (int i = 0; i < count; i++) {
        const struct line *l = &lines[i];
        printf("%-*s  %*s  %*s  %*s  %5s  %s\n", place, l->place, total,
               l->total, used, l->used, free, l->free, l->percent, l->drive);
    }
}

// Laufwerk, auf dem eine Datei liegt, 1 = A:. Negativ = Fehler
static int drive_of(const char *path)
{
    char full[PATH_SIZE];
    int64_t r = (int64_t)bdos_call2(0x60, (uint64_t)path, (uint64_t)full);
    if (r < 0) return (int)r;
    // Das Hauptverzeichnis hat keinen Eintrag, nach dem man fragen könnte
    if (full[3]) {
        r = (int64_t)bdos_call(0x43, (uint64_t)full);
        if (r < 0) return (int)r;
    }
    return full[0] - 'A' + 1;
}

int main(int argc, char **argv)
{
    int shown[DRIVES + 1] = { 0 }, named = 0, failed = 0;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') continue;
        for (const char *o = argv[i] + 1; *o || o == argv[i] + 1; o++) {
            if      (*o == 'h') human = 1;
            else if (*o == 'k') human = 0;
            else {
                fprintf(stderr,
                        "Aufruf: df [-h] [-k] [Laufwerk oder Datei ...]\n");
                return 2;
            }
        }
    }
    strcpy(lines[0].total, human ? "Größe" : "1K-Blöcke");

    bdos_call(0x103, 0);            // eben Eingestecktes soll dabei sein
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == '-') continue;
        named = 1;
        int drive = drive_of(argv[i]);
        if (drive > 0 && drive <= DRIVES) {
            if (shown[drive]) continue;
            shown[drive] = 1;
            if (add(drive) == 0) continue;
            drive = ERR_DRIVE;
        }
        fprintf(stderr, "df: %s: %s\n", argv[i],
                drive == ERR_DRIVE ? "Ungültiges Laufwerk"
                                   : "Datei oder Pfad nicht gefunden");
        failed = 1;
    }
    for (int drive = 1; !named && drive <= DRIVES; drive++)
        add(drive);
    if (count > 1) print_table();
    return failed;
}
