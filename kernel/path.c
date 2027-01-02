// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// path.c: drives and paths

#include "bios.h"
#include "core.h"
#include "path.h"

static struct volume volumes[MAX_DRIVES];

// Every drive has its own current directory, and every core has its own ones
static struct location current_dirs[CORES][MAX_DRIVES];
static int current_drives[CORES];
#define current_dir   current_dirs[core_number()]
#define current_drive current_drives[core_number()]

int drive_mount(int drive, int dev, uint32_t start)
{
    if (fat_mount(&volumes[drive], dev, start) != 0) return -1;
    for (int c = 0; c < CORES; c++) {
        struct location *l = &current_dirs[c][drive];
        l->drive   = drive;
        l->volume  = &volumes[drive];
        l->dir     = volumes[drive].root_cluster;
        l->path[0] = 0;
    }
    return 0;
}

// The current drive stays the same even then. If we suddenly were on A:, the
// next command would hit the wrong files
void drive_unmount(int drive)
{
    for (int c = 0; c < CORES; c++) current_dirs[c][drive].volume = 0;
    volumes[drive].mount      = 0;
}

struct volume *get_drive(int drive)
{
    if (drive < 0 || drive >= MAX_DRIVES) return 0;
    return current_dir[drive].volume;
}

struct volume *find_volume(uint32_t mount)
{
    for (int d = 0; d < MAX_DRIVES; d++)
        if (current_dir[d].volume && volumes[d].mount == mount)
            return &volumes[d];
    return 0;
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

// append src to dst, 0 = it fit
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

// change into a subdirectory, also "." and ".."
static int step(struct location *l, const char *name)
{
    struct fat_entry f;

    if (same_name(name, ".")) return 0;
    if (fat_find(l->volume, l->dir, name, &f) != 0) return -3;
    if (!(f.attr & ATTR_DIR)) return -3;

    // ".." names cluster 0 for the root directory
    l->dir = f.cluster ? f.cluster : l->volume->root_cluster;

    if (same_name(name, "..")) {            // cut off the last part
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
        drive = (path[0] | 0x20) - 'a';     // also upper case
        path += 2;
    }
    if (!get_drive(drive)) return -2;

    *l = current_dir[drive];
    if (is_separator(*path)) {              // starts at the very top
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

    // go up via "..", the limit is for damaged media
    for (int i = 0; i < PATH_SIZE; i++) {
        if (dir == top) return 1;
        if (dir == v->root_cluster) return 0;
        if (fat_find(v, dir, "..", &f) != 0) break;
        dir = f.cluster ? f.cluster : v->root_cluster;
    }
    return 1;                               // unclear, so be careful
}

int path_in_use(const struct volume *v, uint32_t dir)
{
    for (int c = 0; c < CORES; c++)
        for (int i = 0; i < MAX_DRIVES; i++)
            if (current_dirs[c][i].volume == v
                && path_inside(v, current_dirs[c][i].dir, dir))
                return 1;
    return 0;
}

void path_inherit(unsigned n)
{
    for (int i = 0; i < MAX_DRIVES; i++) current_dirs[n][i] = current_dir[i];
    current_drives[n] = current_drive;
}

struct state {
    struct location dirs[MAX_DRIVES];
    int             drive;
};

unsigned path_state_size(void)
{
    return sizeof(struct state);
}

void path_save(void *to)
{
    struct state *s = to;
    for (int i = 0; i < MAX_DRIVES; i++) s->dirs[i] = current_dir[i];
    s->drive = current_drive;
}

// In the meantime a directory may have been deleted, or the medium changed. So look for it
// again if it is not the current one anyway. If it is gone, stay in the main directory
void path_restore(const void *from)
{
    const struct state *s = from;
    for (int i = 0; i < MAX_DRIVES; i++) {
        struct location *now = &current_dir[i];
        const struct location *before = &s->dirs[i];
        if (!now->volume || (now->dir == before->dir && same_name(now->path, before->path)))
            continue;
        now->dir     = now->volume->root_cluster;
        now->path[0] = 0;
        char path[PATH_SIZE + 3] = { 'A' + i, ':', '\\' };
        if (before->volume && before->path[0] && append(path, before->path) == 0)
            path_change(path);
    }
    if (get_drive(s->drive)) current_drive = s->drive;
}

void path_reset(void)
{
    for (int i = 0; i < MAX_DRIVES; i++) {
        struct location *l = &current_dir[i];
        if (!l->volume) continue;
        l->dir     = l->volume->root_cluster;
        l->path[0] = 0;
    }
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
