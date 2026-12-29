// Retro-DOS
// path.c: Laufwerke und Pfade

#include "bios.h"
#include "path.h"

#define MAX_DRIVES 26

static struct volume volumes[MAX_DRIVES];

// Jedes Laufwerk hat sein eigenes aktuelles Verzeichnis
static struct location current_dir[MAX_DRIVES];
static int current_drive = 0;

static void mount(int drive, int dev, int partition)
{
    struct location *l = &current_dir[drive];
    if (fat_mount(&volumes[drive], dev, partition) != 0) return;
    l->drive   = drive;
    l->volume  = &volumes[drive];
    l->dir     = volumes[drive].root_cluster;
    l->path[0] = 0;
}

void drives_init(void)
{
    mount(0, DEV_RAMDISK, 0);       // A: ist die RAM-Disk
    mount(2, DEV_SD, 0);            // C: ist die SD-Karte
    for (int i = 0; i < USB_DISKS; i++)
        mount(3 + i, DEV_USB + i, 0);   // ab D: die USB-Sticks
}

struct volume *get_drive(int drive)
{
    if (drive < 0 || drive >= MAX_DRIVES) return 0;
    return current_dir[drive].volume;
}

int get_current_drive(void)
{
    return current_drive;
}

int set_current_drive(int drive)
{
    if (!get_drive(drive)) return -2;
    current_drive = drive;
    return 0;
}

static int length(const char *s)
{
    int n = 0;
    while (s[n]) n++;
    return n;
}

// src an dst anhängen, 0 = hat gepasst
static int append(char *dst, const char *src)
{
    int n = length(dst);
    if (n + length(src) >= PATH_SIZE) return -1;
    while ((dst[n++] = *src++))
        ;
    return 0;
}

static int is_separator(char c)
{
    return c == '\\' || c == '/';
}

// in ein Unterverzeichnis wechseln, auch "." und ".."
static int step(struct location *l, const char *name)
{
    struct fat_entry f;

    if (same_name(name, ".")) return 0;
    if (fat_find(l->volume, l->dir, name, &f) != 0) return -3;
    if (!(f.attr & ATTR_DIR)) return -3;

    // ".." nennt für das Hauptverzeichnis den Cluster 0
    l->dir = f.cluster ? f.cluster : l->volume->root_cluster;

    if (same_name(name, "..")) {            // letzten Teil abschneiden
        int n = length(l->path);
        while (n > 0 && l->path[n] != '\\') n--;
        l->path[n] = 0;
        return 0;
    }
    if (l->path[0] && append(l->path, "\\") != 0) return -3;
    return append(l->path, f.name) == 0 ? 0 : -3;
}

int path_walk(const char *path, struct location *l, const char **last)
{
    int drive = current_drive;
    if (path[0] && path[1] == ':') {
        drive = (path[0] | 0x20) - 'a';     // auch Großbuchstaben
        path += 2;
    }
    if (!get_drive(drive)) return -2;

    *l = current_dir[drive];
    if (is_separator(*path)) {              // beginnt ganz oben
        l->dir = l->volume->root_cluster;
        l->path[0] = 0;
    }

    for (;;) {
        char part[FAT_NAME_SIZE];
        int n = 0;

        while (is_separator(*path)) path++;
        while (path[n] && !is_separator(path[n])) {
            if (n == FAT_NAME_SIZE - 1) return -3;
            part[n] = path[n];
            n++;
        }
        part[n] = 0;
        if (path[n] == 0) {
            *last = path;
            return 0;
        }
        if (step(l, part) != 0) return -3;
        path += n;
    }
}

int path_find(const char *path, struct location *l, struct fat_entry *f)
{
    const char *last;
    int r = path_walk(path, l, &last);
    if (r != 0) return r;

    if (*last == 0 || same_name(last, ".") || same_name(last, "..")) {
        if (*last && step(l, last) != 0) return -3;
        f->name[0] = f->short_name[0] = 0;
        f->attr    = ATTR_DIR;
        f->cluster = l->dir;
        f->size = f->date = f->time = 0;
        return 0;
    }
    return fat_find(l->volume, l->dir, last, f);
}

int path_inside(const struct volume *v, uint32_t dir, uint32_t top)
{
    struct fat_entry f;

    // über ".." nach oben gehen, die Grenze gilt für kaputte Datenträger
    for (int i = 0; i < PATH_SIZE; i++) {
        if (dir == top) return 1;
        if (dir == v->root_cluster) return 0;
        if (fat_find(v, dir, "..", &f) != 0) break;
        dir = f.cluster ? f.cluster : v->root_cluster;
    }
    return 1;                               // unklar, also vorsichtig sein
}

int path_in_use(const struct volume *v, uint32_t dir)
{
    for (int i = 0; i < MAX_DRIVES; i++)
        if (current_dir[i].volume == v
            && path_inside(v, current_dir[i].dir, dir))
            return 1;
    return 0;
}

int path_change(const char *path)
{
    struct location l;
    const char *last;
    int r = path_walk(path, &l, &last);
    if (r != 0) return r;
    if (*last && step(&l, last) != 0) return -3;
    current_dir[l.drive] = l;
    return 0;
}

int path_current(int drive, char *buf)
{
    if (!get_drive(drive)) return -2;
    buf[0] = 0;
    return append(buf, current_dir[drive].path);
}

int path_full(const char *path, char *buf)
{
    struct location l;
    const char *last;
    int r = path_walk(path, &l, &last);
    if (r != 0) return r;

    buf[0] = 'A' + l.drive;
    buf[1] = ':';
    buf[2] = '\\';
    buf[3] = 0;
    if (append(buf, l.path) != 0) return -3;
    if (l.path[0] && *last && append(buf, "\\") != 0) return -3;
    return append(buf, last) == 0 ? 0 : -3;
}
