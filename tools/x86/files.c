// Retro-DOS
// files.c: handles, paths and searching for files
//
// The handles of the program are numbers in its PSP. They point to our table
// here, several may point to the same entry. The entry has the handle of the
// BDOS

#include <string.h>
#include "util.h"
#include "x86.h"

#define OPEN_MAX 24
#define UNUSED   0xFF

static struct open_file {
    int  count;                     // this many handles point here, 0 = free
    int  bdos;                      // handle there, -1 = NUL
    int  writable;
    char path[PATH_SIZE];
} files[OPEN_MAX];

enum { NO_DEVICE, DEVICE_CON, DEVICE_NUL };

int dos_error(int64_t error)
{
    switch (error) {
        case ERR_NOT_FOUND: return DOS_NOT_FOUND;
        case ERR_DRIVE:     return DOS_DRIVE;
        case ERR_NAME:
        case ERR_PATH:      return DOS_PATH;
        case ERR_TOO_MANY:  return DOS_TOO_MANY;
        case ERR_HANDLE:    return DOS_HANDLE;
        case ERR_SEEK:      return DOS_SEEK;
        case ERR_EXISTS:    return DOS_EXISTS;
        case ERR_CURRENT:   return DOS_CURRENT;
        case ERR_DEVICE:    return DOS_DEVICE;
        case ERR_MEMORY:    return DOS_MEMORY;
        case ERR_FORMAT:
        case ERR_VERSION:
        case ERR_FOREIGN:   return DOS_FORMAT;
        default:            return DOS_ACCESS;
    }
}

// ---- Names ----

static int is_separator(char c)
{
    return c == '\\' || c == '/';
}

static const char *last_part(const char *path)
{
    const char *last = path;
    for (; *path; path++)
        if (is_separator(*path) || *path == ':') last = path + 1;
    return last;
}

// Devices exist in every directory and with every extension. We have no
// printer and no serial port, what goes there disappears
int device_name(const char *path)
{
    static const char names[][7] = {
        "con", "nul", "prn", "aux", "lpt1", "lpt2", "lpt3",
        "com1", "com2", "com3", "com4", "clock$",
    };
    char name[9];
    int n = strlen(path);
    const char *s = n > 2 && path[n - 1] == ':' ? path      // "CON:"
                                                : last_part(path);
    for (n = 0; s[n] && s[n] != '.' && s[n] != ':'; n++) {
        if (n == 8) return NO_DEVICE;
        name[n] = s[n];
    }
    name[n] = 0;
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++)
        if (equal(name, names[i])) return i == 0 ? DEVICE_CON : DEVICE_NUL;
    return NO_DEVICE;
}

// Does this part of a path (n characters) follow the 8.3 rule?
static int is_short(const char *s, int n)
{
    int dot = -1;
    if (n <= 2 && s[0] == '.' && s[n - 1] == '.') return 1;
    for (int i = 0; i < n; i++) {
        if (strchr(" +,;=[]", s[i])) return 0;
        if (s[i] != '.') continue;
        if (dot >= 0 || i == 0) return 0;
        dot = i;
    }
    if (dot == n - 1) return 0;             // "NAME." is the same as "NAME"
    return dot < 0 ? n <= 8 : dot <= 8 && n - dot - 1 <= 3;
}

char upper(char c)
{
    if (c >= 'a' && c <= 'z') return c - ('a' - 'A');
    if ((uint8_t)c == 0x84) return (char)0x8E;      // ä -> Ä
    if ((uint8_t)c == 0x94) return (char)0x99;      // ö -> Ö
    if ((uint8_t)c == 0x81) return (char)0x9A;      // ü -> Ü
    return c;
}

// The BDOS only builds a path if the directories exist. DOS does not check that
static int full_path(char *dst, const char *src)
{
    char start[4] = ".";
    if (bdos_call2(0x60, (uint64_t)src, (uint64_t)dst) == 0) return 0;
    if (src[0] && src[1] == ':') {
        start[0] = src[0];
        start[1] = ':';
        start[2] = '.';
        start[3] = 0;
        src += 2;
    }
    if (bdos_call2(0x60, (uint64_t)start, (uint64_t)dst) != 0) return -1;
    int n = is_separator(*src) ? 3 : strlen(dst);       // from "A:\\" on
    while (is_separator(*src)) src++;
    while (*src) {
        int len = 0;
        while (src[len] && !is_separator(src[len])) len++;
        if (len == 2 && src[0] == '.' && src[1] == '.') {
            if (n <= 3) return -1;
            while (n > 3 && dst[n - 1] != '\\') n--;
            if (n > 3) n--;
        } else if (len != 1 || src[0] != '.') {
            if (n + len + 2 > PATH_SIZE) return -1;
            if (n > 3) dst[n++] = '\\';
            memcpy(&dst[n], src, len);
            n += len;
        }
        src += len;
        if (is_separator(*src) && !src[1] && n > 3) dst[n++] = '\\';
        while (is_separator(*src)) src++;
    }
    dst[n] = 0;
    return 0;
}

int short_path(char *dst, const char *src)
{
    char full[PATH_SIZE], part[PATH_SIZE];
    int n = 0;
    if (full_path(full, src) != 0) return -1;

    // "A:\", then part by part
    for (; n < 3 && full[n]; n++) dst[n] = upper(full[n]);
    const char *s = &full[n];
    while (*s) {
        int len = strcspn(s, "\\");
        const char *name = s;
        struct find_data f;
        if (!is_short(s, len)) {
            copy_text(part, full, s - full + len + 1);
            if (bdos_call2(0x4E, (uint64_t)part, (uint64_t)&f) == 0)
                name = f.short_name;
        }
        for (int i = 0; name == s ? i < len : name[i] != 0; i++)
            if (n < PATH_SIZE - 2) dst[n++] = upper(name[i]);
        s += len;
        if (*s == '\\') {
            s++;
            dst[n++] = '\\';
        }
    }
    dst[n] = 0;
    return 0;
}

// MS-DOS shortens every part of a path to 8.3 characters. We only do that if
// there is no file or directory with the long name
void dos_path(char *dst, const char *src)
{
    char part[PATH_SIZE], name[11];
    int n = 0;
    if (device_name(src)) {
        copy_text(dst, src, PATH_SIZE);
        return;
    }
    if (src[0] && src[1] == ':') {
        dst[n++] = *src++;
        dst[n++] = *src++;
    }
    while (*src && n < PATH_SIZE - 14) {
        if (is_separator(*src)) {
            dst[n++] = *src++;
            continue;
        }
        int len = strcspn(src, "\\/");
        copy_text(part, src, len + 1 < PATH_SIZE - n ? len + 1 : PATH_SIZE - n);
        copy_text(dst + n, part, PATH_SIZE - n);
        src += len;
        split_name(name, part);
        if (is_short(part, strlen(part)) || name[0] == ' ' || name[0] == '.'
            || (int64_t)bdos_call(0x43, (uint64_t)dst) >= 0) {
            n += strlen(part);
            continue;
        }
        for (int i = 0; i < 11; i++) {
            if (i == 8 && name[8] != ' ') dst[n++] = '.';
            if (name[i] != ' ') dst[n++] = name[i];
        }
    }
    dst[n] = 0;
}

void new_name(char *path)
{
    if ((int64_t)bdos_call(0x43, (uint64_t)path) >= 0) return;
    for (char *s = (char *)last_part(path); *s; s++) *s = upper(*s);
}

const char *split_name(char *dst, const char *src)
{
    memset(dst, ' ', 11);
    if (src[0] == '.') {                    // "." and ".."
        while (*src == '.') *dst++ = *src++;
        return src;
    }
    for (int start = 0, end = 8; start < 11; start = 8, end = 11) {
        int n = start;
        for (; (uint8_t)*src > ' ' && !strchr(".:;,=+/\\\"[]<>|", *src); src++) {
            if (*src == '*')
                while (n < end) dst[n++] = '?';
            else if (n < end)
                dst[n++] = upper(*src);
        }
        if (start == 8 || *src != '.') break;
        src++;
    }
    return src;
}

// ---- Table and handles ----

static uint8_t *slot(unsigned handle)       // place in the PSP
{
    if (handle >= read16(psp, PSP_COUNT)) return 0;
    return address(read16(psp, PSP_TABLE + 2),
                   read16(psp, PSP_TABLE) + handle);
}

static struct open_file *get(unsigned handle)
{
    const uint8_t *s = slot(handle);
    if (!s || *s >= OPEN_MAX || files[*s].count == 0) return 0;
    return &files[*s];
}

static int free_handle(void)
{
    for (unsigned i = 0; i < read16(psp, PSP_COUNT); i++)
        if (*slot(i) == UNUSED) return i;
    return ERR_TOO_MANY;
}

static struct open_file *free_entry(void)
{
    for (int i = 0; i < OPEN_MAX; i++)
        if (files[i].count == 0) return &files[i];
    return 0;
}

void files_init(void)
{
    for (int i = 0; i < 20; i++) write8(psp, PSP_HANDLES + i, UNUSED);
    // keyboard, screen, errors, then serial port and printer
    for (int i = 0; i < 5; i++) {
        files[i].count    = 1;
        files[i].bdos     = i < 3 ? i : -1;
        files[i].writable = 1;
        write8(psp, PSP_HANDLES + i, i);
    }
}

static int64_t open_any(const char *path, int mode, int attr, int create)
{
    int handle = free_handle();
    struct open_file *f = free_entry();
    int device = device_name(path);
    int64_t bdos = -1;
    if (handle < 0 || !f) return ERR_TOO_MANY;

    if (device == DEVICE_CON) path = "con";
    if (device != DEVICE_NUL) {
        bdos = create ? bdos_call2(0x3C, (uint64_t)path, attr)
                      : bdos_call2(0x3D, (uint64_t)path, mode);
        if (bdos < 0) return bdos;
    }
    if (device || bdos_call2(0x60, (uint64_t)path, (uint64_t)f->path) != 0)
        f->path[0] = 0;
    f->count    = 1;
    f->bdos     = bdos;
    f->writable = create || mode != OPEN_READ;
    *slot(handle) = f - files;
    return handle;
}

int64_t handle_open(const char *path, int mode)
{
    return open_any(path, mode, 0, 0);
}

int64_t handle_create(const char *path, int attr, int only_new)
{
    char name[PATH_SIZE];
    if (device_name(path)) return open_any(path, OPEN_BOTH, 0, 0);
    if (only_new && (int64_t)bdos_call(0x43, (uint64_t)path) >= 0)
        return ERR_EXISTS;
    copy_text(name, path, sizeof name);
    new_name(name);
    return open_any(name, OPEN_BOTH, attr, 1);
}

int64_t handle_close(unsigned handle)
{
    struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    *slot(handle) = UNUSED;
    if (--f->count > 0 || f->bdos < 3) return 0;
    return bdos_call(0x3E, f->bdos);
}

int64_t handle_duplicate(unsigned handle)
{
    struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    int copy = free_handle();
    if (copy < 0) return copy;
    f->count++;
    *slot(copy) = f - files;
    return copy;
}

int64_t handle_replace(unsigned handle, unsigned target)
{
    struct open_file *f = get(handle);
    if (!f || !slot(target)) return ERR_HANDLE;
    if (handle == target) return 0;
    if (get(target)) handle_close(target);
    f->count++;
    *slot(target) = f - files;
    return 0;
}

int handle_is_console(unsigned handle)
{
    const struct open_file *f = get(handle);
    return f && f->bdos >= 0 && bdos_call(0x44, f->bdos) == 1;
}

int handle_info(unsigned handle)
{
    const struct open_file *f = get(handle);
    if (!f) return -1;
    if (handle_is_console(handle)) return 0x80D3;
    if (f->bdos < 0) return 0x80C4;
    // A file: number of the drive, and that nothing was written so far
    return 0x0040 | (f->path[0] ? (lower(f->path[0]) - 'a') & 0x1F : 0);
}

int64_t handle_read(unsigned handle, void *buf, unsigned n)
{
    const struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    return f->bdos < 0 ? 0 : (int64_t)bdos_call3(0x3F, f->bdos, (uint64_t)buf, n);
}

int64_t handle_seek(unsigned handle, int64_t offset, int from)
{
    const struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    if (f->bdos < 3) return 0;
    return bdos_call3(0x42, f->bdos, offset, from);
}

// Writing 0 bytes sets the size of the file to the current position. The BDOS
// cannot do this, so for a smaller size we write the file again
static int64_t set_size(struct open_file *f)
{
    static const char zeros[512];
    if (f->bdos < 3 || !f->path[0]) return 0;
    if (!f->writable) return ERR_ACCESS;
    int64_t size = bdos_call3(0x42, f->bdos, 0, SEEK_FROM_POS);
    int64_t old  = bdos_call3(0x42, f->bdos, 0, SEEK_FROM_END);
    if (size < 0 || old < 0) return ERR_SEEK;

    while (old < size) {
        int64_t n = size - old > 512 ? 512 : size - old;
        n = bdos_call3(0x40, f->bdos, (uint64_t)zeros, n);
        if (n <= 0) return ERR_FULL;
        old += n;
    }
    if (old == size) return 0;

    void *buf = 0;
    if (size > 0) {
        buf = (void *)bdos_call(0x48, size);
        if (!buf) return ERR_MEMORY;
        bdos_call3(0x42, f->bdos, 0, SEEK_FROM_START);
        if ((int64_t)bdos_call3(0x3F, f->bdos, (uint64_t)buf, size) != size) {
            bdos_call(0x49, (uint64_t)buf);
            return ERR_ACCESS;
        }
    }
    bdos_call(0x3E, f->bdos);
    int64_t bdos = bdos_call2(0x3C, (uint64_t)f->path, 0);
    if (bdos >= 0) {
        f->bdos = bdos;
        if (size > 0
            && (int64_t)bdos_call3(0x40, bdos, (uint64_t)buf, size) != size)
            bdos = ERR_FULL;
    } else {
        f->bdos = -1;
    }
    if (buf) bdos_call(0x49, (uint64_t)buf);
    return bdos < 0 ? bdos : 0;
}

void write_console(const char *s, unsigned n)
{
    static uint16_t cells[80 * 30];
    unsigned start = 0;
    for (unsigned i = 0; i <= n; i++) {
        if (i < n && s[i] != '\t' && s[i] != '\a') continue;
        if (i > start)
            bdos_call3(0x40, HANDLE_ERR, (uint64_t)(s + start), i - start);
        start = i + 1;
        if (i < n && s[i] == '\t') {
            unsigned column = bdos_call(0x102, (uint64_t)cells) & 0xFF;
            bdos_call3(0x40, HANDLE_ERR, (uint64_t)"        ", 8 - column % 8);
        }
    }
}

int64_t handle_write(unsigned handle, const void *buf, unsigned n)
{
    struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    if (n == 0) return set_size(f);
    if (f->bdos < 0) return n;
    if (f->bdos == HANDLE_OUT && handle_is_console(handle)) {
        write_console(buf, n);
        return n;
    }
    return bdos_call3(0x40, f->bdos, (uint64_t)buf, n);
}

int64_t handle_time(unsigned handle, uint16_t *date, uint16_t *time)
{
    const struct open_file *f = get(handle);
    struct find_data d;
    if (!f) return ERR_HANDLE;
    if (!f->path[0]
        || bdos_call2(0x4E, (uint64_t)f->path, (uint64_t)&d) != 0) {
        struct date_time t;                     // a device: now
        bdos_call(0x2A, (uint64_t)&t);
        *date = (t.year - 1980) << 9 | t.month << 5 | t.day;
        *time = t.hour << 11 | t.minute << 5 | t.second / 2;
        return 0;
    }
    *date = d.date;
    *time = d.time;
    return 0;
}

int64_t handle_set_time(unsigned handle, unsigned date, unsigned time)
{
    const struct open_file *f = get(handle);
    if (!f) return ERR_HANDLE;
    if (f->bdos < 3 || !f->path[0]) return 0;
    return bdos_call3(0x57, f->bdos, date, time);
}

// ---- Handles 0 to 2 for others ----

static int64_t before[3];
static int     changed[3];

void std_begin(void)
{
    for (int i = 0; i < 3; i++) {
        const struct open_file *f = get(i);
        changed[i] = f && f->bdos >= 0 && f->bdos != i;
        if (changed[i]) before[i] = bdos_call2(0x46, f->bdos, i);
    }
}

void std_end(void)
{
    for (int i = 0; i < 3; i++)
        if (changed[i]) bdos_call2(0x46, before[i], i);
}

// ---- Searching ----

// The first 21 bytes of the result belong to DOS. We note there how to go on.
// Programs may copy them and continue several searches in turn
struct search {
    uint8_t  drive;
    uint8_t  pattern[11];
    uint8_t  attributes;
    uint8_t  mount[2], index[2], cluster[4];
    // Result
    uint8_t  attr;
    uint8_t  time[2], date[2], size[4];
    char     name[13];
};
_Static_assert(sizeof(struct search) == 43);

static void put(uint8_t *dst, uint32_t value, int bytes)
{
    for (int i = 0; i < bytes; i++) dst[i] = value >> 8 * i;
}

static uint32_t take(const uint8_t *src, int bytes)
{
    uint32_t value = 0;
    for (int i = 0; i < bytes; i++) value |= (uint32_t)src[i] << 8 * i;
    return value;
}

static int matches(const struct search *s, const struct find_data *f)
{
    char name[11];
    // Hidden files and directories only appear if they are asked for
    if (f->attr & ~s->attributes & (FILE_HIDDEN | FILE_DIR | 0x04)) return 0;
    split_name(name, f->short_name);
    for (int i = 0; i < 11; i++)
        if (s->pattern[i] != '?' && s->pattern[i] != (uint8_t)name[i]) return 0;
    return 1;
}

static int report(struct search *s, struct find_data *f, int64_t result)
{
    while (result == 0 && !matches(s, f))
        result = bdos_call(0x4F, (uint64_t)f);
    if (result != 0) f->cluster = 0;
    put(s->mount, f->mount, 2);
    put(s->index, f->index, 2);
    put(s->cluster, f->cluster, 4);
    if (result != 0) return DOS_NO_MORE;

    s->attr = f->attr;
    put(s->time, f->time, 2);
    put(s->date, f->date, 2);
    put(s->size, f->size, 4);
    copy_text(s->name, f->short_name, sizeof s->name);
    return 0;
}

int find_first(const char *pattern, int attributes, uint8_t *dta)
{
    struct search *s = (struct search *)dta;
    struct find_data f;
    char all[PATH_SIZE + 2];
    const char *last = last_part(pattern);

    memset(s, 0, sizeof *s);
    s->attributes = attributes;
    split_name((char *)s->pattern, last);
    if (pattern[0] && pattern[1] == ':')
        s->drive = lower(pattern[0]) - 'a' + 1;

    if (attributes == 0x08) {               // name of the medium
        struct drive_info d;
        if (bdos_call2(0x36, s->drive, (uint64_t)&d) != 0) return DOS_PATH;
        if (!d.label[0]) return DOS_NO_MORE;
        s->attr = 0x08;
        copy_text(s->name, d.label, sizeof s->name);
        return 0;
    }
    copy_text(all, pattern, last - pattern + 1);
    strcat(all, "*");
    int64_t r = bdos_call2(0x4E, (uint64_t)all, (uint64_t)&f);
    if (r == ERR_DRIVE || r == ERR_PATH) return DOS_PATH;
    if (device_name(last)) {                // is in every directory
        copy_text(s->name, last, sizeof s->name);
        for (char *p = s->name; *p; p++) *p = upper(*p);
        s->attr = 0x40;
        return 0;
    }
    return report(s, &f, r);
}

int find_next(uint8_t *dta)
{
    struct search *s = (struct search *)dta;
    struct find_data f;
    f.mount   = take(s->mount, 2);
    f.index   = take(s->index, 2);
    f.cluster = take(s->cluster, 4);
    strcpy(f.pattern, "*");
    if (f.cluster == 0) return DOS_NO_MORE;
    return report(s, &f, bdos_call(0x4F, (uint64_t)&f));
}

// ---- File control blocks ----

// DOS 1 knew no paths. A file control block has the drive, then the name with
// 11 characters. COMMAND.COM of MS-DOS still searches this way. If there is an
// FFh in front of it, this extended block also has the attributes
#define FCB_NAME    1
#define FCB_NEW     0x11            // for renaming: the new name
#define FCB_NOTES   0x18            // 8 bytes for DOS

static uint8_t *skip_extension(uint8_t *fcb, int *attributes)
{
    *attributes = fcb[0] == 0xFF ? fcb[6] : 0;
    return fcb[0] == 0xFF ? fcb + 7 : fcb;
}

// "a:*" for the directory in which the file control block searches
static void fcb_path(char *dst, const uint8_t *fcb, const char *name)
{
    *dst = 0;
    if (fcb[0]) {
        *dst++ = 'a' + fcb[0] - 1;
        *dst++ = ':';
    }
    copy_text(dst, name, 14);
}

// Name with 11 characters -> "NAME.EXT"
static void join_name(char *dst, const uint8_t *name)
{
    for (int i = 0; i < 11; i++) {
        if (i == 8 && name[8] != ' ') *dst++ = '.';
        if (name[i] != ' ') *dst++ = name[i];
    }
    *dst = 0;
}

static int fcb_search(const uint8_t *fcb, int attributes, struct search *s,
                      int first)
{
    char pattern[16], name[14];
    if (!first) return find_next((uint8_t *)s);
    join_name(name, &fcb[FCB_NAME]);
    if (device_name(name)) {
        fcb_path(pattern, fcb, name);
        return find_first(pattern, attributes, (uint8_t *)s);
    }
    fcb_path(pattern, fcb, "*.*");
    int error = find_first(pattern, attributes, (uint8_t *)s);
    if (error || attributes == 0x08) return error;
    // It has found the first one of all files, now with the right name
    memcpy(s->pattern, &fcb[FCB_NAME], 11);
    for (int i = 0; i < 11; i++)
        if (s->pattern[i] != '?')
            s->pattern[i] = upper(s->pattern[i]);
    split_name(name, s->name);
    for (int i = 0; i < 11; i++)
        if (s->pattern[i] != '?' && s->pattern[i] != (uint8_t)name[i])
            return find_next((uint8_t *)s);
    return 0;
}

int fcb_find(uint8_t *fcb, uint8_t *dta, int first)
{
    struct search s;
    int attributes, extended = fcb[0] == 0xFF;
    fcb = skip_extension(fcb, &attributes);

    memset(&s, 0, sizeof s);
    s.attributes = attributes;
    memcpy(s.pattern, &fcb[FCB_NAME], 11);
    memcpy(s.mount, &fcb[FCB_NOTES], 8);
    int error = fcb_search(fcb, attributes, &s, first);
    if (error) return error;
    memcpy(&fcb[FCB_NOTES], s.mount, 8);

    // The result looks like the entry on the disk, preceded by the drive
    if (extended) {
        memset(dta, 0, 7);
        dta[0] = 0xFF;
        dta[6] = attributes;
        dta += 7;
    }
    dta[0] = fcb[0] ? fcb[0] : bdos_call(0x19, 0) + 1;
    memset(++dta, 0, 32);
    if (s.attr & 0x08) {
        memset(dta, ' ', 11);
        memcpy(dta, s.name, strlen(s.name) > 11 ? 11 : strlen(s.name));
    } else {
        split_name((char *)dta, s.name);
    }
    dta[11] = s.attr;
    memcpy(&dta[22], s.time, 2);
    memcpy(&dta[24], s.date, 2);
    memcpy(&dta[28], s.size, 4);
    return 0;
}

int fcb_delete(uint8_t *fcb)
{
    struct search s;
    char path[16];
    int attributes, count = 0;
    fcb = skip_extension(fcb, &attributes);
    for (int r = fcb_search(fcb, 0, &s, 1); r == 0; r = find_next((uint8_t *)&s)) {
        fcb_path(path, fcb, s.name);
        int64_t error = bdos_call(0x41, (uint64_t)path);
        if (error) return dos_error(error);
        count++;
    }
    return count > 0 ? 0 : DOS_NOT_FOUND;
}

int fcb_rename(uint8_t *fcb)
{
    struct search s;
    char from[16], to[16], name[14];
    uint8_t parts[11];
    int attributes, count = 0;
    fcb = skip_extension(fcb, &attributes);
    for (int r = fcb_search(fcb, attributes, &s, 1); r == 0;
         r = find_next((uint8_t *)&s)) {
        split_name((char *)parts, s.name);
        for (int i = 0; i < 11; i++)                // "?" keeps the character
            if (fcb[FCB_NEW + i] != '?') parts[i] = upper(fcb[FCB_NEW + i]);
        join_name(name, parts);
        fcb_path(from, fcb, s.name);
        fcb_path(to, fcb, name);
        int64_t error = bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
        if (error) return error == ERR_EXISTS ? DOS_ACCESS : dos_error(error);
        count++;
    }
    return count > 0 ? 0 : DOS_NOT_FOUND;
}
