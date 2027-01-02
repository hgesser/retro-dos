// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// file.c: open files

#include "bios.h"
#include "clock.h"
#include "core.h"
#include "file.h"
#include "memory.h"
#include "path.h"

void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n);      // lib.c

#define FIRST_FILE 3            // before that: keyboard, screen, errors
#define MAX_FILES  32
#define PIPE_MAX   0x4000000UL     // 64 MB may wait in a pipe

static struct pipe {
    uint8_t *data;
    uint64_t size, from, to;            // what nobody has read yet
} pipes[MAX_FILES / 2];

static struct open_file {
    int                  used;
    unsigned             references;    // that many handles refer to it
    struct volume       *volume;    // 0 = medium was removed
    struct fat_entry     entry;     // entry in the directory
    struct fat_cursor    cursor;
    uint32_t             pos;       // continue here
    int                  writable;
    int                  changed;   // entry still has to be written
    int                  keep_time; // time was set with 57h
    int                  full;      // something did not fit any more
    int                  device;    // CON, NUL or a pipe instead of a file
    struct pipe         *pipe;
} files[MAX_FILES];

enum { NO_DEVICE, DEVICE_CON, DEVICE_NUL, DEVICE_PIPE };

// What do the handles of each program refer to? Several can refer to the same file, then
// they share its position. A child of fork() gets a copy of the table, see fork.c
enum { CLOSED, CONSOLE, FILES };        // FILES + n: files[n]
static uint8_t handles[LEVELS][HANDLES];

// Numbers of files for file_redirect(). No handle is that large
#define TOKEN 0x100

// Where the handle of the running program is in the table, 0 = there is no such handle
static uint8_t *entry_of(int handle)
{
    return handle < 0 || handle >= HANDLES ? 0 : &handles[exec_level()][handle];
}

static struct open_file *file_in(int entry)
{
    return entry < FILES ? 0 : &files[entry - FILES];
}

// The file of a handle, 0 = it is closed or the console
static struct open_file *file_of(int handle)
{
    const uint8_t *e = entry_of(handle);
    return e ? file_in(*e) : 0;
}

static int is_console(int handle)
{
    const uint8_t *e = entry_of(handle);
    return e && (*e == CONSOLE || (*e >= FILES && file_in(*e)->device == DEVICE_CON));
}

int file_is_console(int handle)
{
    return core_number() == 0 && is_console(handle);    // the others have none
}

// The first free handle from this number on, or ERR_...
static int free_handle(int from)
{
    for (int h = from; h < HANDLES; h++)
        if (*entry_of(h) == CLOSED) return h;
    return ERR_TOO_MANY;
}

static void set_entry(uint8_t *entry, int value)
{
    *entry = value;
    if (file_in(value)) file_in(value)->references++;
}

static int finish_file(struct open_file *f);

// Close a handle, and the file if it was the last one
static int drop(uint8_t *entry)
{
    struct open_file *f = file_in(*entry);
    *entry = CLOSED;
    return f && --f->references == 0 ? finish_file(f) : 0;
}

int file_redirect(int handle, int nr)
{
    uint8_t *entry = entry_of(nr);
    if (!entry) return ERR_HANDLE;
    int old = *entry >= FILES ? TOKEN + *entry : *entry == CONSOLE && nr < FIRST_FILE ? nr : 0;
    if (handle == -1) return *entry == CLOSED ? ERR_HANDLE : old;

    int value = CLOSED;
    if (handle >= TOKEN + FILES && handle < TOKEN + FILES + MAX_FILES) {
        if (file_in(handle - TOKEN)->used) value = handle - TOKEN;
    } else if (handle >= 0 && handle < FIRST_FILE) {
        value = CONSOLE;                // not where this handle is redirected to
    } else if (entry_of(handle)) {
        value = *entry_of(handle);
    }
    if (value == CLOSED) return ERR_HANDLE;
    if (value != *entry) {
        drop(entry);
        set_entry(entry, value);
    }
    return old;
}

int file_duplicate(int handle, int from)
{
    const uint8_t *entry = entry_of(handle);
    if (!entry || *entry == CLOSED) return ERR_HANDLE;
    if (from < 0 || from >= HANDLES) return ERR_INVALID;
    int h = free_handle(from < FIRST_FILE ? FIRST_FILE : from);
    if (h >= 0) set_entry(entry_of(h), *entry);
    return h;
}

void file_inherit(unsigned level)
{
    const int first = level % (PROG_MAX + 1) <= 1;
    for (int i = 0; i < FIRST_FILE; i++) {
        drop(&handles[level][i]);
        set_entry(&handles[level][i], first ? CONSOLE : handles[level - 1][i]);
    }
}

void file_fork(uint8_t *saved)
{
    for (int i = 0; i < HANDLES; i++) {
        saved[i] = *entry_of(i);
        set_entry(entry_of(i), saved[i]);       // now there are two of them
    }
}

void file_end_fork(const uint8_t *saved)
{
    for (int i = 0; i < HANDLES; i++) {
        drop(entry_of(i));
        *entry_of(i) = saved[i];
    }
}

static int device_name(const char *path)
{
    if (same_name(path, "con")) return DEVICE_CON;
    if (same_name(path, "nul")) return DEVICE_NUL;
    return NO_DEVICE;
}

// Is the file already open? Several may read at the same time, but whoever
// writes or deletes needs it exclusively
static int in_use(const struct volume *v, const struct fat_entry *e,
                  int for_writing)
{
    for (int i = 0; i < MAX_FILES; i++) {
        const struct open_file *f = &files[i];
        if (f->used && f->volume == v
            && f->entry.pos.cluster == e->pos.cluster
            && f->entry.pos.index == e->pos.index
            && (for_writing || f->writable))
            return 1;
    }
    return 0;
}

static struct open_file *free_file(void)
{
    if (free_handle(FIRST_FILE) < 0) return 0;
    for (int i = 0; i < MAX_FILES; i++)
        if (!files[i].used) return &files[i];
    return 0;
}

static int start_file(struct open_file *f, struct volume *v,
                      const struct fat_entry *e, int writable)
{
    f->used      = 1;
    f->references = 0;
    f->volume    = v;
    f->entry     = *e;
    f->pos       = 0;
    f->writable  = writable;
    f->changed   = 0;
    f->keep_time = 0;
    f->full      = 0;
    f->device    = NO_DEVICE;
    f->pipe      = 0;
    fat_open(&f->cursor, e);
    int handle = free_handle(FIRST_FILE);       // see free_file()
    set_entry(entry_of(handle), f - files + FILES);
    return handle;
}

static int start_device(int device)
{
    static const struct fat_entry none;
    struct open_file *f = free_file();
    if (!f) return ERR_TOO_MANY;
    int handle = start_file(f, 0, &none, 1);
    f->device = device;
    return handle;
}

int file_pipe(int *handles)
{
    struct pipe *p = pipes;
    for (struct open_file *f = files; f < files + MAX_FILES; f++)
        if (f->used && f->pipe == p) {          // look at the next one, from the beginning
            if (++p == pipes + MAX_FILES / 2) return ERR_TOO_MANY;
            f = files - 1;
        }
    int in = start_device(DEVICE_PIPE);
    if (in < 0) return in;
    int out = start_device(DEVICE_PIPE);
    if (out < 0) {
        drop(entry_of(in));
        return out;
    }
    *p = (struct pipe){ 0 };
    file_of(in)->pipe = file_of(out)->pipe = p;
    file_of(in)->writable = 0;
    handles[0] = in;
    handles[1] = out;
    return 0;
}

// Is another end of this pipe open, for writing or for reading?
static int has_end(const struct pipe *p, int writable)
{
    for (struct open_file *f = files; f < files + MAX_FILES; f++)
        if (f->used && f->pipe == p && f->writable == writable) return 1;
    return 0;
}

static int64_t read_pipe(struct pipe *p, uint8_t *buf, uint64_t n)
{
    if (n > p->to - p->from) n = p->to - p->from;
    memcpy(buf, p->data + p->from, n);
    p->from += n;
    return n;
}

static int64_t write_pipe(struct pipe *p, const uint8_t *buf, uint64_t n)
{
    if (!has_end(p, 0)) return ERR_BROKEN;      // nobody will ever read it
    if (p->from == p->to) p->from = p->to = 0;
    if (n > PIPE_MAX - (p->to - p->from)) return ERR_FULL;
    if (p->to + n > p->size) {
        uint64_t size = 0x10000, used = p->to - p->from;
        while (size < 2 * (used + n)) size *= 2;
        uint8_t *data = (uint8_t *)memory_allocate_for(MEMORY_KERNEL, size);
        if (!data) return ERR_FULL;
        memcpy(data, p->data + p->from, used);
        if (p->data) memory_release((uint64_t)p->data);
        *p = (struct pipe){ data, size, 0, used };
    }
    memcpy(p->data + p->to, buf, n);
    p->to += n;
    return n;
}

int file_open(const char *path, int mode)
{
    struct location l;
    struct fat_entry e;
    int writing = mode != OPEN_READ;

    if (device_name(path)) return start_device(device_name(path));
    int r = path_find(path, &l, &e);
    if (r != 0) return r;
    if (e.attr & ATTR_DIR) return ERR_ACCESS;
    if (writing && (e.attr & ATTR_READONLY)) return ERR_ACCESS;
    if (in_use(l.volume, &e, writing)) return ERR_ACCESS;

    struct open_file *f = free_file();
    if (!f) return ERR_TOO_MANY;
    return start_file(f, l.volume, &e, writing);
}

int file_create(const char *path, int attr)
{
    struct location l;
    struct fat_entry e;
    const char *last;

    if (device_name(path)) return start_device(device_name(path));
    struct open_file *f = free_file();
    if (!f) return ERR_TOO_MANY;
    int r = path_walk(path, &l, &last);
    if (r != 0) return r;

    if (fat_find(l.volume, l.dir, last, &e) == 0) {     // truncate an existing
                                                        // one
        if (e.attr & (ATTR_DIR | ATTR_READONLY)) return ERR_ACCESS;
        if (in_use(l.volume, &e, 1)) return ERR_ACCESS;
        uint32_t old = e.cluster;
        e.cluster = 0;
        e.size = 0;
        r = fat_update(l.volume, &e);
        if (r == 0) r = fat_release(l.volume, old);
    } else {
        attr &= ATTR_READONLY | ATTR_HIDDEN;
        r = fat_create(l.volume, l.dir, last, attr | ATTR_ARCHIVE, &e);
    }
    if (r != 0) return r;

    int handle = start_file(f, l.volume, &e, 1);
    f->changed = 1;
    return handle;
}

int file_delete(const char *path)
{
    struct location l;
    struct fat_entry e;
    int r = path_find(path, &l, &e);
    if (r != 0) return r;
    if (e.attr & (ATTR_DIR | ATTR_READONLY)) return ERR_ACCESS;
    if (in_use(l.volume, &e, 1)) return ERR_ACCESS;
    return fat_delete(l.volume, &e);
}

int file_rename(const char *from, const char *to)
{
    struct location l, target;
    struct fat_entry e;
    const char *last;

    int r = path_find(from, &l, &e);
    if (r != 0) return r;
    r = path_walk(to, &target, &last);
    if (r != 0) return r;
    if (e.name[0] == 0) return ERR_ACCESS;          // root directory, "."
    if (l.volume != target.volume) return ERR_DEVICE;

    if (e.attr & ATTR_DIR) {
        if (path_in_use(l.volume, e.cluster)) return ERR_CURRENT;
        if (path_inside(l.volume, target.dir, e.cluster))
            return ERR_ACCESS;                      // into itself
    } else if (in_use(l.volume, &e, 1)) {
        return ERR_ACCESS;
    }
    return fat_rename(l.volume, &e, target.dir, last);
}

int file_set_attr(const char *path, int attr)
{
    const int allowed = ATTR_READONLY | ATTR_HIDDEN | ATTR_SYSTEM | ATTR_ARCHIVE;
    struct location l;
    struct fat_entry e;
    int r = path_find(path, &l, &e);
    if (r != 0) return r;
    if (e.name[0] == 0) return ERR_ACCESS;          // root directory, "."
    if (in_use(l.volume, &e, 1)) return ERR_ACCESS;
    e.attr = (e.attr & ~allowed) | (attr & allowed);
    r = fat_update(l.volume, &e);
    return r != 0 ? r : fat_flush(l.volume);
}

int dir_create(const char *path)
{
    struct location l;
    const char *last;
    int r = path_walk(path, &l, &last);
    return r != 0 ? r : fat_mkdir(l.volume, l.dir, last);
}

int dir_delete(const char *path)
{
    struct location l;
    struct fat_entry e;
    int r = path_find(path, &l, &e);
    if (r != 0) return r;
    if (!(e.attr & ATTR_DIR)) return ERR_PATH;
    if (path_in_use(l.volume, e.cluster)) return ERR_CURRENT;
    if (e.name[0] == 0 || (e.attr & ATTR_READONLY)) return ERR_ACCESS;
    r = fat_empty(l.volume, e.cluster);
    return r != 0 ? r : fat_delete(l.volume, &e);
}

// Remember the time for the entry, it is written on close
int file_set_time(int handle, uint16_t date, uint16_t time)
{
    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (!f->writable) return ERR_ACCESS;
    f->entry.date = date;
    f->entry.time = time;
    f->keep_time  = 1;
    f->changed    = 1;
    return 0;
}

// Write size, first cluster and time to the directory
static int write_entry(struct open_file *f)
{
    if (f->device || !f->changed) return 0;
    if (!f->volume) return ERR_DRIVE;
    f->entry.cluster = f->cursor.first;
    f->entry.size    = f->cursor.size;
    f->entry.attr   |= ATTR_ARCHIVE;
    if (!f->keep_time) clock_fat(&f->entry.date, &f->entry.time);
    int r = fat_update(f->volume, &f->entry);
    if (r == 0) r = fat_flush(f->volume);
    if (r == 0) f->changed = 0;
    return r == 0 && f->full ? ERR_FULL : r;
}

static int finish_file(struct open_file *f)
{
    f->used = 0;
    struct pipe *p = f->pipe;
    if (p && p->data && !has_end(p, 0) && !has_end(p, 1)) {
        memory_release((uint64_t)p->data);
        p->data = 0;
    }
    return write_entry(f);
}

// The file stays open, but what was written so far is safe from now on
int file_commit(int handle)
{
    struct open_file *f = file_of(handle);
    return f ? write_entry(f) : ERR_HANDLE;
}

int file_close(int handle)
{
    if (handle >= 0 && handle < FIRST_FILE) return 0;
    uint8_t *entry = entry_of(handle);
    if (!entry || *entry == CLOSED) return ERR_HANDLE;
    struct open_file *f = file_of(handle);
    int r = f && f->references > 1 ? write_entry(f) : 0;
    int last = drop(entry);
    return last != 0 ? last : r;
}

void file_forget(const struct volume *v)
{
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].used && files[i].volume == v) files[i].volume = 0;
}

void file_close_all(unsigned level)
{
    for (int i = 0; i < HANDLES; i++) drop(&handles[level][i]);
}

// Keyboard: returns whole lines with \r\n at the end. What does not fit into
// the program's buffer comes with the next call. Ctrl-Z ends the input, the
// next call then returns 0
static int64_t read_console(char *buf, uint64_t n)
{
    static uint8_t line[2 + 128 + 2];
    static unsigned pos = 0, len = 0;
    static int ended = 0;

    if (n == 0 || core_number() != 0) return 0;
    if (pos == len && !ended) {
        line[0] = 128;
        len = pos = 0;
        if (read_line(line, 0) != 0) return ERR_BREAK;
        while (len < line[1] && line[2 + len] != 0x1A) len++;
        if (len < line[1]) {
            ended = 1;
        } else {
            line[2 + len++] = '\r';
            line[2 + len++] = '\n';
        }
    }
    if (pos == len) {                   // only after Ctrl-Z
        ended = 0;
        return 0;
    }
    uint64_t done = 0;
    while (done < n && pos < len)
        buf[done++] = line[2 + pos++];
    return done;
}

int64_t file_read(int handle, void *buf, uint64_t n)
{
    if (is_console(handle)) return read_console(buf, n);
    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (f->device == DEVICE_NUL) return 0;
    if (f->device == DEVICE_PIPE)
        return f->writable ? ERR_ACCESS : read_pipe(f->pipe, buf, n);
    if (!f->volume) return ERR_DRIVE;
    int64_t done = fat_read_at(f->volume, &f->cursor, f->pos, buf, n);
    if (done > 0) f->pos += done;
    return done;
}

static int64_t write_console(const char *s, uint64_t n)
{
    if (core_number() != 0) core_print(s, n);
    else for (uint64_t i = 0; i < n; i++)
        bios.conout(s[i]);
    return n;
}

int64_t file_write(int handle, const void *buf, uint64_t n)
{
    if (is_console(handle)) return write_console(buf, n);
    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (f->device == DEVICE_NUL) return n;
    if (f->device == DEVICE_PIPE)
        return f->writable ? write_pipe(f->pipe, buf, n) : ERR_ACCESS;
    if (!f->volume) return ERR_DRIVE;
    if (!f->writable) return ERR_ACCESS;
    int64_t done = fat_write_at(f->volume, &f->cursor, f->pos, buf, n);
    if (done > 0) {
        f->pos += done;
        f->changed = 1;
        f->keep_time = 0;
    }
    if (done >= 0 && (uint64_t)done < n) f->full = 1;
    return done;
}

int64_t file_seek(int handle, int64_t offset, int from)
{
    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (f->device == DEVICE_PIPE) return ERR_SEEK;
    if (f->device) return 0;

    int64_t pos = offset;
    if (from == SEEK_FROM_POS) pos += f->pos;
    else if (from == SEEK_FROM_END) pos += f->cursor.size;
    else if (from != SEEK_FROM_START) return ERR_SEEK;

    if (pos < 0 || pos > 0xFFFFFFFF) return ERR_SEEK;
    f->pos = pos;
    return pos;
}
