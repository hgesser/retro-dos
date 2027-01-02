// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// file.c: open files

#include "bios.h"
#include "clock.h"
#include "core.h"
#include "file.h"
#include "fork.h"
#include "memory.h"
#include "path.h"

void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n);      // lib.c

#define FIRST_FILE 3            // before that: keyboard, screen, errors
#define MAX_FILES  20
#define PIPE_MAX   0x4000000UL     // 64 MB may wait in a pipe

static struct pipe {
    uint8_t *data;
    uint64_t size, from, to;            // what nobody has read yet
} pipes[MAX_FILES / 2];

static struct open_file {
    int                  used;
    uint32_t             handles;   // bit n: copy n of the program has not closed it, see
                                    // fork.c. 0 = only a redirection needs it
    unsigned             owner;     // level of the program, see exec.c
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

// Where do handles 0 to 2 point? For each program: 0 to 2 = console, otherwise
// the handle of an open file. Every copy of a program has its own ones
static int std[LEVELS][FORKS + 1][FIRST_FILE];

static struct open_file *get_file(int handle)
{
    int i = handle - FIRST_FILE;
    if (i < 0 || i >= MAX_FILES || !files[i].used) return 0;
    return &files[i];
}

// The same for a number from the program. It may have closed the file, but only for itself
static struct open_file *own_file(int handle)
{
    struct open_file *f = get_file(handle);
    return f && f->owner == exec_level() && !(f->handles & 1U << fork_depth()) ? 0 : f;
}

// The file the program means, 0 = none
static struct open_file *file_of(int handle)
{
    if (handle < 0 || handle >= FIRST_FILE) return own_file(handle);
    return get_file(std[exec_level()][fork_depth()][handle]);
}

static int resolve(int handle)
{
    if (handle < 0 || handle >= FIRST_FILE) return handle;
    return std[exec_level()][fork_depth()][handle];
}

int file_is_console(int handle)
{
    int h = resolve(handle);
    const struct open_file *f = file_of(handle);
    if (core_number() != 0) return 0;           // there is none
    return f ? f->device == DEVICE_CON : h < FIRST_FILE;
}

// Does any program have a redirection to this file?
static int is_redirected(const struct open_file *f)
{
    const int *s = &std[0][0][0], *end = s + sizeof std / sizeof *s;
    while (s < end && *s != f - files + FIRST_FILE) s++;
    return s < end;
}

static int finish_file(struct open_file *f);

// End it if nobody needs it any more
static int release(struct open_file *f)
{
    return f && f->used && !f->handles && !is_redirected(f) ? finish_file(f) : 0;
}

int file_redirect(int handle, int nr)
{
    if (nr < 0 || nr >= FIRST_FILE) return ERR_HANDLE;
    int *entry = &std[exec_level()][fork_depth()][nr];
    int old = *entry;
    if (handle == -1) return old;
    // The file of a redirection may be given back, even if the program has closed it
    if (handle < 0 || (handle >= FIRST_FILE && !get_file(handle)))
        return ERR_HANDLE;
    *entry = handle;
    release(get_file(old));
    return old;
}

static void no_redirections(unsigned level, unsigned depth)
{
    for (int i = 0; i < FIRST_FILE; i++) std[level][depth][i] = i;
}

// The caller is the last copy of its program
void file_inherit(unsigned level)
{
    no_redirections(level, 0);
    if (level % (PROG_MAX + 1) <= 1) return;
    unsigned depth = fork_depth_of(level - 1);
    for (int i = 0; i < FIRST_FILE; i++) std[level][0][i] = std[level - 1][depth][i];
}

void file_fork(void)
{
    const unsigned level = exec_level(), depth = fork_depth();
    for (int i = 0; i < FIRST_FILE; i++) std[level][depth][i] = std[level][depth - 1][i];
    for (struct open_file *f = files; f < files + MAX_FILES; f++)
        if (f->used && f->owner == level && f->handles & 1U << (depth - 1))
            f->handles |= 1U << depth;
}

void file_end_fork(void)
{
    const unsigned level = exec_level(), depth = fork_depth();
    no_redirections(level, depth);
    for (struct open_file *f = files; f < files + MAX_FILES; f++) {
        if (f->owner == level) f->handles &= ~(1U << depth);
        release(f);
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
    for (int i = 0; i < MAX_FILES; i++)
        if (!files[i].used) return &files[i];
    return 0;
}

static int start_file(struct open_file *f, struct volume *v,
                      const struct fat_entry *e, int writable)
{
    f->used      = 1;
    f->handles   = 1U << fork_depth();
    f->owner     = exec_level();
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
    return f - files + FIRST_FILE;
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
        finish_file(get_file(in));
        return out;
    }
    *p = (struct pipe){ 0 };
    get_file(in)->pipe  = get_file(out)->pipe = p;
    get_file(in)->writable = 0;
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
    struct open_file *f = own_file(handle);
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
    struct open_file *f = own_file(handle);
    if (!f) return ERR_HANDLE;
    f->handles = f->owner == exec_level() ? f->handles & ~(1U << fork_depth()) : 0;
    if (f->handles || is_redirected(f)) return write_entry(f);
    return finish_file(f);
}

void file_forget(const struct volume *v)
{
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].used && files[i].volume == v) files[i].volume = 0;
}

void file_close_all(unsigned owner)
{
    no_redirections(owner, 0);
    for (int i = 0; i < MAX_FILES; i++)
        if (files[i].used && files[i].owner == owner)
            finish_file(&files[i]);
        else
            release(&files[i]);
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
    if (handle == HANDLE_IN && resolve(handle) < FIRST_FILE)
        return read_console(buf, n);

    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (f->device == DEVICE_CON) return read_console(buf, n);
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
    if ((handle == HANDLE_OUT || handle == HANDLE_ERR)
        && resolve(handle) < FIRST_FILE)
        return write_console(buf, n);

    struct open_file *f = file_of(handle);
    if (!f) return ERR_HANDLE;
    if (f->device == DEVICE_CON) return write_console(buf, n);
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
