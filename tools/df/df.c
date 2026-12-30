// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// df.c: show size and free space of the drives
//
// df [-h] [-k] [drive or file ...]
//   -h = sizes with K, M, G and T,   -k = in blocks of 1024 bytes

#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

#define DRIVES 26

struct line {
    char place[48];                 // on which medium
    char total[24], used[24], free[24], percent[8];
    char drive[4];
};

static struct line lines[DRIVES + 1];   // the first one is the heading
static int count = 1;
static int human = 0;

static void place_text(int drive, char *s, size_t size)
{
    struct drive_place p;
    size_t n = 0;
    s[0] = 0;
    if ((int64_t)bdos_call2(0x106, drive, (uint64_t)&p) != 0) return;
    if (p.type == PLACE_RAMDISK) {
        snprintf(s, size, _("RAM disk"));
        return;                     // always has just one
    }
    n = p.type == PLACE_SD
        ? snprintf(s, size, _("SD card"))
        : snprintf(s, size, _("USB device %u"), p.device);
    if (p.slot)
        n += snprintf(s + n, size - n, _(", slot %u"), p.slot);
    if (p.partition)
        snprintf(s + n, size - n, _(", partition %u"), p.partition);
}

// As in Unix we always round up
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
        snprintf(s, size, _("%u.%u%c"), (unsigned)tenths / 10,
                 (unsigned)tenths % 10, *letter);
    else
        snprintf(s, size, "%u%c", (unsigned)((bytes + unit - 1) / unit),
                 *letter);
}

// drive: 1 = A:, returns 0 = OK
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

// Drive that holds a file, 1 = A:. Negative = error
static int drive_of(const char *path)
{
    char full[PATH_SIZE];
    int64_t r = (int64_t)bdos_call2(0x60, (uint64_t)path, (uint64_t)full);
    if (r < 0) return (int)r;
    // The root directory has no entry one could ask for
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
                        _("Usage: df [-h] [-k] [drive or file ...]\n"));
                return 2;
            }
        }
    }
    snprintf(lines[0].place, sizeof lines[0].place, "%s", _("Medium"));
    snprintf(lines[0].total, sizeof lines[0].total, "%s",
             human ? _("Size") : _("1K blocks"));
    snprintf(lines[0].used, sizeof lines[0].used, "%s", _("Used"));
    snprintf(lines[0].free, sizeof lines[0].free, "%s", _("Free"));
    snprintf(lines[0].percent, sizeof lines[0].percent, "%s", _("Use%"));
    snprintf(lines[0].drive, sizeof lines[0].drive, "%s", _("Drv"));

    bdos_call(0x103, 0);            // include what was just plugged in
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
                drive == ERR_DRIVE ? _("Invalid drive")
                                   : _("File or path not found"));
        failed = 1;
    }
    for (int drive = 1; !named && drive <= DRIVES; drive++)
        add(drive);
    if (count > 1) print_table();
    return failed;
}
