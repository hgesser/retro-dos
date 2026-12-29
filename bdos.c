// Retro-DOS
// bdos.c

#include "bios.h"
#include "bdos.h"
#include "fat.h"

#define MAX_DRIVES 26

static struct volume drives[MAX_DRIVES];    // 0 = A:, 1 = B:, ...

void bdos_init(void)
{
    fat_mount(&drives[0], DEV_RAMDISK, 0);  // A: ist die RAM-Disk
}

struct volume *get_drive(int drive)
{
    if (drive < 0 || drive >= MAX_DRIVES || drives[drive].cluster_size == 0)
        return 0;
    return &drives[drive];
}

struct volume *split_drive(const char **name)
{
    const char *n = *name;
    int drive = 0;                          // vorerst ist A: das aktuelle
    if (n[0] && n[1] == ':') {
        drive = (n[0] | 0x20) - 'a';        // auch Großbuchstaben
        *name += 2;
    }
    return get_drive(drive);
}

static void copy_str(char *dst, const char *src)
{
    while ((*dst++ = *src++))
        ;
}

static uint64_t drive_info(uint64_t drive, struct drive_info *d)
{
    struct volume *v = get_drive(drive == 0 ? 0 : (int)drive - 1);
    if (!v) return (uint64_t)-1;

    uint64_t bytes = v->cluster_size * 512;     // pro Cluster
    fat_label(v, d->label);
    d->total = v->cluster_count * bytes;
    d->free  = fat_free(v) * bytes;
    return 0;
}

static uint64_t find_next(struct find_data *d)
{
    struct dir_pos p = { d->cluster, d->index };
    struct fat_entry f;

    while (fat_next(d->volume, &p, &f)) {
        if (!match_name(d->pattern, f.name)
            && !match_name(d->pattern, f.short_name))
            continue;
        d->cluster = p.cluster;
        d->index   = p.index;
        copy_str(d->name, f.name);
        copy_str(d->short_name, f.short_name);
        d->attr = f.attr;
        d->date = f.date;
        d->time = f.time;
        d->size = f.size;
        return 0;
    }
    d->cluster = 0;                 // auch weitere Aufrufe finden nichts
    return (uint64_t)-1;
}

static uint64_t find_first(const char *pattern, struct find_data *d)
{
    d->cluster = 0;
    d->volume = split_drive(&pattern);
    if (!d->volume) return (uint64_t)-2;

    unsigned n = 0;
    while (pattern[n]) n++;
    if (n >= sizeof d->pattern) return (uint64_t)-1;
    copy_str(d->pattern, pattern);

    struct dir_pos p;
    fat_first(d->volume, &p);
    d->cluster = p.cluster;
    d->index   = p.index;
    return find_next(d);
}

static void print_str(const char *s)
{
    while (*s)
        bios.conout(*s++);
}

// Zeile mit Backspace einlesen, Enter beendet
static void read_line(uint8_t *buf)
{
    uint8_t max = buf[0];
    uint8_t n = 0;

    if (max == 0) return;

    for (;;) {
        char c = bios.conin();
        if (c == '\r')
            break;
        if (c == '\b' || c == 0x7F) {
            if (n > 0) {
                n--;
                print_str("\b \b");     // zurück, löschen, zurück
            }
            continue;
        }
        if ((uint8_t)c < 0x20 || n >= max - 1)
            continue;                   // Steuerzeichen oder voll
        buf[2 + n++] = c;
        bios.conout(c);
    }
    buf[1] = n;
    buf[2 + n] = 0;
    print_str("\r\n");
}

void bdos(struct frame *f)
{
    switch (f->x[8]) {
        case 0x01: {        // Zeichen lesen, mit Echo
            char c = bios.conin();
            bios.conout(c);
            f->x[0] = (uint8_t)c;
            break;
        }
        case 0x02:          // Zeichen ausgeben
            bios.conout((char)f->x[0]);
            break;
        case 0x09:          // Text ausgeben, endet mit 0
            print_str((const char *)f->x[0]);
            break;
        case 0x0A:          // Zeile lesen, x0 = Puffer
            read_line((uint8_t *)f->x[0]);
            break;
        case 0x36:          // Name, Größe und freier Platz eines Laufwerks
            f->x[0] = drive_info(f->x[0], (struct drive_info *)f->x[1]);
            break;
        case 0x4E:          // erste passende Datei suchen
            f->x[0] = find_first((const char *)f->x[0],
                                 (struct find_data *)f->x[1]);
            break;
        case 0x4F:          // nächste passende Datei
            f->x[0] = find_next((struct find_data *)f->x[0]);
            break;
        case 0x4B:          // Programm starten: x0 = Name, x1 = Parameter
            f->x[0] = exec((const char *)f->x[0], (const char *)f->x[1]);
            break;
        case 0x4D:          // Rückgabewert des letzten Programms
            f->x[0] = exec_code();
            break;
        case 0x4C:          // Programm beenden, Code in x0
            exit_user(f->x[0]);
        default:            // unbekannte Funktion
            f->x[0] = (uint64_t)-1;
    }
}
