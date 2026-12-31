// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sftp.c: the protocol of scp, sftp and most programs that show the files of another
// computer: SFTP version 3, draft-ietf-secsh-filexfer-02, and some additions of OpenSSH.
// Every request has a number, and the answer has the same one

#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "names.h"
#include "transfer.h"

enum { INIT = 1, VERSION, OPEN, CLOSE, READ, WRITE, LSTAT, FSTAT, SETSTAT, FSETSTAT,
       OPENDIR, READDIR, REMOVE, MKDIR, RMDIR, REALPATH, STAT, RENAME, READLINK, SYMLINK,
       STATUS = 101, HANDLE, DATA, NAMES, ATTRS, EXTENDED = 200, EXTENDED_REPLY };
enum { OK, END, NO_FILE_THERE, DENIED, FAILURE, BAD_MESSAGE, UNSUPPORTED = 8 };
enum { FOR_READ = 1, FOR_WRITE = 2, APPEND = 4, CREATE = 8, TRUNCATE = 16, ONLY_NEW = 32 };
enum { HAS_SIZE = 1, HAS_OWNER = 2, HAS_MODE = 4, HAS_TIME = 8 };

#define PACKET_MAX  0x11000                 // others also allow at least 34000
#define ANSWER_MAX  (TRANSFER_BLOCK + 0x800)
#define HANDLES     8
#define OPEN_FILES  8                       // of all visitors, others need some, too
#define DRIVES      26

static int open_files;

struct handle {
    enum { FREE, IS_FILE, IS_DIRECTORY, IS_ROOT } kind;
    uint32_t     number;                    // never the same again
    int          file, append;
    char         dos[PATH_SIZE];
    struct ffblk found;
    int          more;                      // found has a file, for IS_ROOT the next drive
};

struct sftp {
    int           ready;                    // the versions are clear
    uint32_t      next, id;                 // number of the next handle, of this request
    struct handle handles[HANDLES];
    // What is left of the request
    const char   *data;
    size_t        left;
    int           bad;                      // it was too short
};

// ---- Read the request ----

static const char *take(struct sftp *s, size_t size)
{
    const char *data = s->data;
    if (size > s->left) {
        s->bad = 1;
        s->left = 0;
        return 0;
    }
    s->data += size;
    s->left -= size;
    return data;
}

static uint32_t get32(struct sftp *s)
{
    uint32_t n;
    const char *data = take(s, 4);
    if (!data) return 0;
    memcpy(&n, data, 4);
    return __builtin_bswap32(n);
}

static uint64_t get64(struct sftp *s)
{
    uint64_t high = get32(s);
    return high << 32 | get32(s);
}

static const char *get_string(struct sftp *s, uint32_t *size)
{
    *size = get32(s);
    return take(s, *size);
}

// A text for C. Returns 0 if it does not fit or contains a 0
static int get_text(struct sftp *s, char *to, size_t room)
{
    uint32_t size;
    const char *text = get_string(s, &size);
    *to = 0;
    if (!text || size >= room || memchr(text, 0, size)) return 0;
    memcpy(to, text, size);
    to[size] = 0;
    return 1;
}

static int get_name_how(struct sftp *s, char *dos, int how)
{
    char name[NAME_SIZE];
    return get_text(s, name, sizeof name) ? name_to_dos(dos, name, how) : NAME_BAD;
}

static int get_name(struct sftp *s, char *dos)
{
    return get_name_how(s, dos, 0);
}

static struct handle *get_handle(struct sftp *s)
{
    uint32_t size, number;
    const char *text = get_string(s, &size);
    if (!text || size != 4) return 0;
    memcpy(&number, text, 4);
    for (int i = 0; i < HANDLES; i++)
        if (s->handles[i].kind != FREE && s->handles[i].number == number)
            return &s->handles[i];
    return 0;
}

struct wishes { uint32_t what; uint64_t size; uint32_t time; };

static struct wishes get_wishes(struct sftp *s)
{
    struct wishes w = { .what = get32(s) };
    if (w.what & HAS_SIZE) w.size = get64(s);
    if (w.what & HAS_OWNER) get64(s);
    if (w.what & HAS_MODE) get32(s);        // our files do not have such permissions
    if (w.what & HAS_TIME) {
        get32(s);                           // last access
        w.time = get32(s);
    }
    return w;
}

// ---- Write the answer ----

struct answer { char data[ANSWER_MAX]; size_t size; };
static struct answer a;                     // there is always only one

static void put8(uint8_t n)    { a.data[a.size++] = n; }
static void put32(uint32_t n)
{
    n = __builtin_bswap32(n);
    memcpy(a.data + a.size, &n, 4);
    a.size += 4;
}
static void put64(uint64_t n)
{
    put32(n >> 32);
    put32(n);
}
static void put_text(const char *text)
{
    size_t size = strlen(text);
    put32(size);
    memcpy(a.data + a.size, text, size);
    a.size += size;
}

static void start_answer(struct sftp *s, int kind)
{
    a.size = 4;                             // the size comes at the end
    put8(kind);
    if (kind != VERSION) put32(s->id);
}

static void send_answer(struct transfer *t)
{
    uint32_t size = __builtin_bswap32(a.size - 4);
    memcpy(a.data, &size, 4);
    transfer_put(t, a.data, a.size);
}

static void put_properties(const struct properties *p)
{
    put32(HAS_SIZE | HAS_MODE | HAS_TIME);
    put64(p->size);
    put32((p->directory ? 040755 : 0100644) & (p->readonly ? ~0222 : ~0));
    put32(p->time);
    put32(p->time);
}

static void send_status(struct transfer *t, int code, const char *text)
{
    start_answer(t->data, STATUS);
    put32(code);
    put_text(text);
    put_text("");                           // language
    send_answer(t);
}

// ERR_... or 0
static void send_result(struct transfer *t, int64_t error)
{
    char text[200];
    int code = error >= 0 ? OK : error == ERR_NOT_FOUND || error == ERR_PATH
               || error == ERR_DRIVE ? NO_FILE_THERE : error == ERR_ACCESS ? DENIED : FAILURE;
    if (error < 0) error_text(text, sizeof text, (int)error);
    send_status(t, code, error < 0 ? text : "");
}

static void send_properties(struct transfer *t, const struct properties *p)
{
    start_answer(t->data, ATTRS);
    put_properties(p);
    send_answer(t);
}

// ---- Handles ----

static struct handle *new_handle(struct sftp *s, int kind, const char *dos)
{
    for (int i = 0; i < HANDLES; i++) {
        struct handle *h = &s->handles[i];
        if (h->kind != FREE) continue;
        memset(h, 0, sizeof *h);
        h->kind = kind;
        h->number = s->next++;
        strcpy(h->dos, dos);
        return h;
    }
    return 0;
}

static void send_handle(struct transfer *t, const struct handle *h)
{
    start_answer(t->data, HANDLE);
    put32(4);
    memcpy(a.data + a.size, &h->number, 4);
    a.size += 4;
    send_answer(t);
}

static int close_handle(struct handle *h)
{
    int result = 0;
    if (h->kind == IS_FILE) {
        result = file_shut(h->file);
        open_files--;
    }
    h->kind = FREE;
    return result;
}

static void open_file(struct transfer *t, struct sftp *s)
{
    char dos[PATH_SIZE];
    struct properties p;
    int name = get_name(s, dos);
    uint32_t how = get32(s);
    if (name != NAME_OK) return send_result(t, name == NAME_ROOT ? ERR_ACCESS : ERR_NAME);
    if (open_files >= OPEN_FILES) return send_result(t, ERR_TOO_MANY);
    int exists = properties_get(dos, &p) == 0, file;
    if (exists && p.directory) return send_result(t, ERR_ACCESS);
    if (exists && (how & CREATE) && (how & ONLY_NEW)) return send_result(t, ERR_EXISTS);
    if (!(how & (FOR_WRITE | APPEND)))   file = file_open_read(dos);
    else if (exists && !(how & TRUNCATE)) file = file_open_old(dos);
    else if (exists || (how & CREATE))   file = file_open_new(dos);
    else                                 file = ERR_NOT_FOUND;
    if (file < 0) return send_result(t, file);
    struct handle *h = new_handle(s, IS_FILE, dos);
    if (!h) {
        file_shut(file);
        return send_result(t, ERR_TOO_MANY);
    }
    h->file = file;
    h->append = (how & APPEND) != 0;
    open_files++;
    send_handle(t, h);
}

static void read_file(struct transfer *t, struct sftp *s)
{
    struct handle *h = get_handle(s);
    uint64_t position = get64(s);
    uint32_t size = get32(s);
    if (!h || h->kind != IS_FILE) return send_result(t, ERR_HANDLE);
    if (size > TRANSFER_BLOCK) size = TRANSFER_BLOCK;
    start_answer(s, DATA);
    int64_t n = file_get(h->file, position, a.data + a.size + 4, size);
    if (n < 0) return send_result(t, n);
    if (n == 0 && size > 0) return send_status(t, END, "");
    put32(n);
    a.size += n;
    send_answer(t);
}

static void write_file(struct transfer *t, struct sftp *s)
{
    struct handle *h = get_handle(s);
    uint64_t position = get64(s);
    uint32_t size;
    const char *data = get_string(s, &size);
    if (!h || h->kind != IS_FILE) return send_result(t, ERR_HANDLE);
    if (!data) return send_status(t, BAD_MESSAGE, "");
    if (h->append) position = bdos_call3(0x42, h->file, 0, SEEK_END);
    send_result(t, size ? file_put(h->file, position, data, size) : 0);
}

static int size_of(struct handle *h, struct properties *p)
{
    int64_t size = bdos_call3(0x42, h->file, 0, SEEK_END);
    if (size < 0) return (int)size;
    int result = properties_get(h->dos, p);
    p->size = size;                         // the directory gets it when the file is closed
    return result;
}

// ---- Size and time ----

static int change_file(struct handle *h, const struct wishes *w)
{
    int result = 0;
    if (w->what & HAS_SIZE) {
        struct properties p;
        result = size_of(h, &p);
        if (result == 0 && w->size == 0 && p.size > 0) {
            file_shut(h->file);
            int file = file_open_new(h->dos);
            if (file < 0) {
                open_files--;
                h->kind = FREE;
                return file;
            }
            h->file = file;
        } else if (result == 0 && w->size > (uint64_t)p.size) {
            result = (int)file_put(h->file, w->size - 1, "", 1);
            if (result > 0) result = 0;
        } else if (result == 0 && w->size < (uint64_t)p.size) {
            return ERR_ACCESS;              // DOS can only make a file empty
        }
    }
    if (result == 0 && (w->what & HAS_TIME)) result = file_time(h->file, w->time);
    return result;
}

static void set_properties(struct transfer *t, struct sftp *s, int by_handle)
{
    char dos[PATH_SIZE];
    struct properties p;
    struct handle *h = 0, own = { .kind = IS_FILE };
    int name = NAME_OK;
    if (by_handle) h = get_handle(s);
    else           name = get_name(s, dos);
    struct wishes w = get_wishes(s);
    if (by_handle) return send_result(t, h && h->kind == IS_FILE ? change_file(h, &w)
                                                                 : ERR_HANDLE);
    if (name != NAME_OK) return send_result(t, name == NAME_ROOT ? 0 : ERR_NAME);
    int result = properties_get(dos, &p);
    // Directories keep the time of the copy
    if (result != 0 || p.directory || !(w.what & (HAS_SIZE | HAS_TIME)))
        return send_result(t, result);
    for (int i = 0; i < HANDLES; i++)
        if (s->handles[i].kind == IS_FILE && stricmp(s->handles[i].dos, dos) == 0)
            return send_result(t, change_file(&s->handles[i], &w));
    own.file = file_open_old(dos);
    if (own.file < 0) return send_result(t, own.file);
    strcpy(own.dos, dos);
    open_files++;
    result = change_file(&own, &w);
    int closed = close_handle(&own);
    send_result(t, result ? result : closed);
}

// ---- Directories ----

static void put_entry(const char *name, const struct properties *p)
{
    char line[NAME_SIZE + 100], date[32];
    time_t now = time(0);
    struct tm when = *gmtime(&p->time);
    strftime(date, sizeof date, now - p->time < 180 * 86400 && p->time <= now + 86400
             ? "%b %e %H:%M" : "%b %e  %Y", &when);
    snprintf(line, sizeof line, "%c%s    1 retro    retro    %10lld %s %s",
             p->directory ? 'd' : '-', p->readonly ? (p->directory ? "r-xr-xr-x" : "r--r--r--")
             : p->directory ? "rwxr-xr-x" : "rw-r--r--", (long long)p->size, date, name);
    put_text(name);
    put_text(line);
    put_properties(p);
}

static void open_directory(struct transfer *t, struct sftp *s)
{
    char dos[PATH_SIZE + 4];
    struct properties p;
    int name = get_name(s, dos);
    if (name == NAME_BAD) return send_result(t, ERR_NAME);
    if (name == NAME_OK) {
        int result = properties_get(dos, &p);
        if (result != 0 || !p.directory) return send_result(t, result ? result : ERR_PATH);
    }
    struct handle *h = new_handle(s, name == NAME_ROOT ? IS_ROOT : IS_DIRECTORY,
                                  name == NAME_ROOT ? "" : dos);
    if (!h) return send_result(t, ERR_TOO_MANY);
    if (name == NAME_OK) {
        size_t n = strlen(dos);
        strcpy(dos + n, dos[n - 1] == '\\' ? "*" : "\\*");
        h->more = findfirst(dos, &h->found, FA_DIREC | FA_HIDDEN | FA_SYSTEM) == 0;
    }
    send_handle(t, h);
}

static int next_entry(struct handle *h, char *name, struct properties *p)
{
    if (h->kind == IS_ROOT) {
        char dos[] = "a:\\";
        while (h->more < DRIVES) {
            dos[0] = 'a' + h->more++;
            if (properties_get(dos, p) != 0) continue;
            sprintf(name, "%.2s", dos);
            return 1;
        }
        return 0;
    }
    if (!h->more) return 0;
    name_utf8(name, NAME_SIZE, h->found.ff_name);
    properties_from(&h->found, p);
    h->more = findnext(&h->found) == 0;
    return 1;
}

static void read_directory(struct transfer *t, struct sftp *s)
{
    char name[NAME_SIZE];
    struct properties p;
    struct handle *h = get_handle(s);
    uint32_t count = 0, big_endian;
    if (!h || (h->kind != IS_DIRECTORY && h->kind != IS_ROOT)) return send_result(t, ERR_HANDLE);
    start_answer(s, NAMES);
    size_t place = a.size;
    put32(0);
    while (count < 64 && a.size + 2 * NAME_SIZE + 200 < sizeof a.data && next_entry(h, name, &p)) {
        put_entry(name, &p);
        count++;
    }
    if (count == 0) return send_status(t, END, "");
    big_endian = __builtin_bswap32(count);
    memcpy(a.data + place, &big_endian, 4);
    send_answer(t);
}

// ---- Names ----

static void tell_properties(struct transfer *t, struct sftp *s)
{
    char dos[PATH_SIZE];
    struct properties p = { .directory = 1 };
    int name = get_name(s, dos), result = 0;
    if (name == NAME_BAD) return send_result(t, ERR_NOT_FOUND);
    if (name == NAME_OK) result = properties_get(dos, &p);
    if (result != 0) return send_result(t, result);
    send_properties(t, &p);
}

static void full_name(struct transfer *t, struct sftp *s)
{
    char dos[PATH_SIZE], name[NAME_SIZE] = "/";
    // sftp puts the current directory in front of "cd d:/". Only here, because the name of
    // a file must never lead to another drive
    int kind = get_name_how(s, dos, NAME_DRIVE);
    if (kind == NAME_BAD) return send_result(t, ERR_NOT_FOUND);
    if (kind == NAME_OK) name_from_dos(name, dos);
    start_answer(s, NAMES);
    put32(1);
    put_text(name);
    put_text(name);
    put32(0);                               // no properties
    send_answer(t);
}

// replace = 1: a file with the new name goes away
static void rename_file(struct transfer *t, struct sftp *s, int replace)
{
    char from[PATH_SIZE], to[PATH_SIZE];
    struct properties p;
    int old = get_name(s, from), new = get_name(s, to);
    if (old != NAME_OK || new != NAME_OK) return send_result(t, ERR_NAME);
    int result = properties_get(from, &p);
    if (result != 0) return send_result(t, result);
    result = (int)bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
    if (result == ERR_EXISTS && replace && !p.directory && stricmp(from, to) != 0) {
        result = (int)bdos_call(0x41, (uint64_t)to);
        if (result == 0) result = (int)bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
    }
    send_result(t, result);
}

static void with_name(struct transfer *t, struct sftp *s, int function)
{
    char dos[PATH_SIZE];
    int name = get_name(s, dos);
    send_result(t, name == NAME_OK ? (int)bdos_call(function, (uint64_t)dos)
                   : name == NAME_ROOT ? ERR_ACCESS : ERR_NAME);
}

static void tell_space(struct transfer *t, struct sftp *s)
{
    char dos[PATH_SIZE];
    struct drive_info info;
    if (get_name(s, dos) != NAME_OK
        || (int64_t)bdos_call2(0x36, (dos[0] | 0x20) - 'a' + 1, (uint64_t)&info) < 0)
        return send_result(t, ERR_DRIVE);
    start_answer(s, EXTENDED_REPLY);
    put64(512);                             // size of a block, twice
    put64(512);
    put64(info.total / 512);
    put64(info.free / 512);
    put64(info.free / 512);
    for (int i = 0; i < 5; i++) put64(0);   // FAT does not count files
    put64(255);                             // longest name
    send_answer(t);
}

static void extended(struct transfer *t, struct sftp *s)
{
    char name[64];
    if (!get_text(s, name, sizeof name))                    send_status(t, UNSUPPORTED, "");
    else if (strcmp(name, "posix-rename@openssh.com") == 0) rename_file(t, s, 1);
    else if (strcmp(name, "statvfs@openssh.com") == 0)      tell_space(t, s);
    else                                                    send_status(t, UNSUPPORTED, "");
}

// ---- Requests ----

static void tell_version(struct transfer *t, struct sftp *s)
{
    s->ready = 1;
    start_answer(s, VERSION);
    put32(3);
    put_text("posix-rename@openssh.com");
    put_text("1");
    put_text("statvfs@openssh.com");
    put_text("2");
    send_answer(t);
}

static void request(struct transfer *t, struct sftp *s)
{
    struct handle *h;
    struct properties p;
    int kind = (uint8_t)*take(s, 1), result;
    if (kind == INIT) return tell_version(t, s);
    s->id = get32(s);
    if (!s->ready || s->bad) return transfer_end(t, 1);
    switch (kind) {
        case OPEN:     return open_file(t, s);
        case CLOSE:
            h = get_handle(s);
            return send_result(t, h ? close_handle(h) : ERR_HANDLE);
        case READ:     return read_file(t, s);
        case WRITE:    return write_file(t, s);
        case FSTAT:
            h = get_handle(s);
            result = h && h->kind == IS_FILE ? size_of(h, &p) : ERR_HANDLE;
            if (result != 0) return send_result(t, result);
            return send_properties(t, &p);
        case SETSTAT:  return set_properties(t, s, 0);
        case FSETSTAT: return set_properties(t, s, 1);
        case OPENDIR:  return open_directory(t, s);
        case READDIR:  return read_directory(t, s);
        case REMOVE:   return with_name(t, s, 0x41);
        case MKDIR:    return with_name(t, s, 0x39);
        case RMDIR:    return with_name(t, s, 0x3A);
        case REALPATH: return full_name(t, s);
        case LSTAT:                         // there are no links
        case STAT:     return tell_properties(t, s);
        case RENAME:   return rename_file(t, s, 0);
        case EXTENDED: return extended(t, s);
        default:       return send_status(t, UNSUPPORTED, "");
    }
}

static int work(struct transfer *t)
{
    struct sftp *s = t->data;
    size_t waiting = t->in_end - t->in_start;
    uint32_t size = 0;
    if (waiting >= 4) {
        memcpy(&size, t->in + t->in_start, 4);
        size = __builtin_bswap32(size);
        if (size == 0 || size > PACKET_MAX) {
            fprintf(stderr, "sftp: %s\n", _("the other side does not follow the protocol"));
            transfer_end(t, 1);
            return 1;
        }
    }
    if (waiting < 4 || waiting - 4 < size) {
        if (t->ended) transfer_end(t, waiting > 0);
        return t->ended;
    }
    if (transfer_room(t) < sizeof a.data) return 0;
    s->data = t->in + t->in_start + 4;
    s->left = size;
    s->bad = 0;
    t->in_start += size + 4;
    request(t, s);
    return 1;
}

static void stop(struct transfer *t)
{
    struct sftp *s = t->data;
    for (int i = 0; i < HANDLES; i++)
        if (s->handles[i].kind != FREE) close_handle(&s->handles[i]);
}

int sftp_start(struct transfer *t)
{
    t->data = calloc(1, sizeof(struct sftp));
    t->work = work;
    t->stop = stop;
    return t->data != 0;
}
