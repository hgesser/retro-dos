// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// tar.c: pack files into an archive and get them out again
//
// tar c|x|t [fvkzjJ1-9] archive [-C directory] [file ...]
//
// Packing is done directly with libs/pack, without starting gzip, bzip2 or xz.
// An archive consists of blocks of 512 bytes: a header with name and size
// before every file, two empty blocks at the end

#include <dir.h>
#include <io.h>
#include <nls.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "names.h"
#include "pack.h"

#define BLOCK 512

// Header in "ustar" format, numbers are text in base 8
struct header {
    char name[100], mode[8], uid[8], gid[8], size[12], time[12], sum[8];
    char type;
    char link[100], magic[6], version[2], user[32], group[32];
    char major[8], minor[8], prefix[155], rest[12];
};
_Static_assert(sizeof(struct header) == BLOCK, "the header must be one block");

static const struct pack_format *const formats[] = {
    &pack_gzip, &pack_bzip2, &pack_xz, 0
};

static const struct pack_format *format = 0;
static int  level = 0, verbose = 0, keep = 0, failed = 0;
static FILE *messages;          // list, goes to stderr if the archive
                                // itself goes to the output
static struct pack_file *archive;
static uint8_t buffer[65536];

static void complain(const char *name, const char *text)
{
    fflush(stdout);
    fprintf(stderr, "tar: %s: %s\n", name, text);
    failed = 1;
}

static int usage(void)
{
    fprintf(stderr,
        _("Usage: tar c|x|t [options] f archive [-C directory] [file ...]\n"
          "  c  create       x  extract        t  list the content\n"
          "  z  gzip         j  bzip2          J  xz       -1 to -9  level\n"
          "  v  name the files                 k  keep existing files\n"
          "  C  from or to this directory\n"
          "Examples: tar czf games.tgz games     tar xf games.tgz\n"
          "Without z, j and J the extension of the archive decides.\n"));
    return 2;
}

// ---- Creating ----

static uint32_t sum_of(const struct header *h)
{
    // The field itself counts as eight spaces here
    const uint8_t *p = (const uint8_t *)h;
    uint32_t sum = 8 * ' ';
    for (int i = 0; i < BLOCK; i++) sum += p[i];
    for (int i = 0; i < 8; i++)     sum -= (uint8_t)h->sum[i];
    return sum;
}

static int write_header(struct header *h, char type, int64_t size, time_t time)
{
    char text[24];
    memcpy(h->mode, type == '5' ? "0000755" : "0000644", 8);
    memcpy(h->uid, "0000000", 8);
    memcpy(h->gid, "0000000", 8);
    snprintf(text, sizeof text, "%011lo", (unsigned long)size);
    memcpy(h->size, text, 12);
    snprintf(text, sizeof text, "%011lo", (unsigned long)time);
    memcpy(h->time, text, 12);
    h->type = type;
    memcpy(h->magic, "ustar", 6);
    memcpy(h->version, "00", 2);
    snprintf(text, sizeof text, "%06lo", (unsigned long)sum_of(h));
    memcpy(h->sum, text, 7);
    h->sum[7] = ' ';
    return pack_write(archive, h, BLOCK);
}

static int fill_block(int64_t size)
{
    static const uint8_t zero[BLOCK];
    int rest = size % BLOCK;
    return rest ? pack_write(archive, zero, BLOCK - rest) : 0;
}

// Write the name to the header. Long ones and those with umlauts first get an
// entry of their own of type x: "length path=name", the length includes itself
static int write_name(struct header *h, const char *name, time_t time)
{
    int length = strlen(name), plain = 1;
    for (const char *c = name; *c; c++) if (*c & 0x80) plain = 0;
    memset(h, 0, sizeof *h);
    if (plain && length <= 100) {
        memcpy(h->name, name, length);
        return 0;
    }
    if (plain && length <= 255) {
        // Front part to prefix, the split is at a /
        for (const char *s = strchr(name, '/'); s; s = strchr(s + 1, '/')) {
            int front = s - name, back = length - front - 1;
            if (front > 155) break;
            if (back > 100 || back == 0) continue;
            memcpy(h->prefix, name, front);
            memcpy(h->name, s + 1, back);
            return 0;
        }
    }

    char record[ARCHIVE_NAME + 32];
    int size = length + 7, digits = 1;          // " path=" and "\n"
    for (int limit = 10; size + digits >= limit; limit *= 10) digits++;
    size += digits;
    snprintf(record, sizeof record, "%d path=%s\n", size, name);
    strcpy(h->name, "PaxHeader");
    int r = write_header(h, 'x', size, time);
    if (!r) r = pack_write(archive, record, size);
    if (!r) r = fill_block(size);
    memset(h, 0, sizeof *h);
    // For programs that do not know this entry
    for (int i = 0; i < 100 && name[i]; i++)
        h->name[i] = name[i] & 0x80 ? '_' : name[i];
    return r;
}

// PACK_...
static int add_file(const struct found *f)
{
    char name[ARCHIVE_NAME];
    struct header h;
    time_t time = time_from_fat(f->date, f->time);

    name_to_archive(name, f->path + f->skip);
    if (verbose) fprintf(messages, "%s\n", f->path + f->skip);
    if (f->attr & FA_DIREC) {
        strcat(name, "/");
        int r = write_name(&h, name, time);
        return r ? r : write_header(&h, '5', 0, time);
    }

    int64_t in = bdos_call2(0x3D, (uint64_t)f->path, OPEN_READ);
    if (in < 0) {
        complain(f->path, _("cannot open"));
        return 0;
    }
    int r = write_name(&h, name, time);
    if (!r) r = write_header(&h, '0', f->size, time);

    // The size is already in the header, so exactly that much must come
    int64_t left = f->size;
    int short_file = 0;
    while (left > 0 && !r) {
        int64_t want = left < (int64_t)sizeof buffer ? left
                                                     : (int64_t)sizeof buffer;
        int64_t n = short_file ? 0 : (int64_t)bdos_call3(0x3F, in,
                                                 (uint64_t)buffer, want);
        if (n <= 0) {
            short_file = 1;
            memset(buffer, 0, want);
            n = want;
        }
        r = pack_write(archive, buffer, n);
        left -= n;
    }
    bdos_call(0x3E, in);
    if (short_file) complain(f->path, _("read error, filled the rest with zeros"));
    return r ? r : fill_block(f->size);
}

static int create(const char *name, int handle, char **args)
{
    struct names files = { 0 };
    const char *base = "";
    int error = 0;

    for (; *args; args++) {
        if (strcmp(*args, "-C") == 0) {
            if (args[1]) base = *++args;
            continue;
        }
        int n = names_find(&files, base, *args, 1);
        if (n < 0) return PACK_MEMORY;
        if (n == 0) complain(*args, _("File not found"));
    }

    // Knowing the approximate size, xz needs little memory for small archives
    struct pack_info info = { .level = level, .size = 2 * BLOCK };
    for (int i = 0; i < files.count; i++)
        info.size += files.list[i].size + 2 * BLOCK;
    archive = pack_writer(handle, format, &info);
    if (!archive) return PACK_MEMORY;
    for (int i = 0; i < files.count && !error; i++) {
        // The archive may be in the same directory
        if (name && name_same_file(name, files.list[i].path)) continue;
        error = add_file(&files.list[i]);
    }
    memset(buffer, 0, 2 * BLOCK);
    if (!error) error = pack_write(archive, buffer, 2 * BLOCK);
    int r = pack_finish(archive);
    return error ? error : r;
}

// ---- Reading ----

struct entry {
    char    name[ARCHIVE_NAME];
    char    type;
    int64_t size;
    time_t  time;
};

// n bytes, returns PACK_END at the end of the archive
static int read_all(void *data, size_t n)
{
    int64_t r = pack_read(archive, data, n);
    if (r < 0) return r;
    if (r == 0) return PACK_END;
    return r == (int64_t)n ? 0 : PACK_SHORT;
}

static int64_t rounded(int64_t size)
{
    return (size + BLOCK - 1) / BLOCK * BLOCK;
}

static int skip(int64_t n)
{
    while (n > 0) {
        size_t part = n < (int64_t)sizeof buffer ? n : (int64_t)sizeof buffer;
        int r = read_all(buffer, part);
        if (r) return r < 0 ? r : PACK_SHORT;
        n -= part;
    }
    return 0;
}

// Number in base 8. Very large ones are binary, then bit 7 is set
static int64_t number(const char *s, int size)
{
    int64_t v = 0;
    if (*s & 0x80) {
        v = *s & 0x3F;
        for (int i = 1; i < size; i++) v = v << 8 | (uint8_t)s[i];
        return v;
    }
    for (int i = 0; i < size && s[i]; i++)
        if (s[i] >= '0' && s[i] <= '7') v = v << 3 | (s[i] - '0');
    return v;
}

// Content of a special entry as text, 0 = OK
static int read_text(char *text, size_t room, int64_t size)
{
    size_t n = size < (int64_t)room - 1 ? size : (int64_t)room - 1;
    int r = n ? read_all(text, n) : 0;
    text[n] = 0;
    if (r) return r < 0 ? r : PACK_SHORT;
    return skip(rounded(size) - n);
}

// Evaluate lines "length key=value\n"
static void read_records(char *text, struct entry *e, int64_t *size)
{
    for (char *s = text; *s; ) {
        char *key;
        long length = strtol(s, &key, 10);
        if (length <= 0 || length > (long)strlen(s) || *key != ' ') return;
        char *end = s + length;
        end[-1] = 0;
        key++;
        char *value = strchr(key, '=');
        if (value) {
            *value++ = 0;
            if (strcmp(key, "path") == 0)
                snprintf(e->name, sizeof e->name, "%s", value);
            else if (strcmp(key, "size") == 0)  *size = atol(value);
            else if (strcmp(key, "mtime") == 0) e->time = atol(value);
        }
        s = end;
    }
}

// Read the next entry: 0, PACK_END or an error
static int next_entry(struct entry *e)
{
    static char text[16384];
    struct header h;
    int64_t size = -1;
    e->name[0] = 0;
    e->time = -1;

    for (;;) {
        int r = read_all(&h, BLOCK);
        if (r) return r;
        if (h.name[0] == 0 && h.magic[0] == 0) return PACK_END;
        if (number(h.sum, 8) != sum_of(&h)) return PACK_DAMAGED;
        e->type = h.type;
        e->size = number(h.size, 12);
        if (e->size < 0) return PACK_DAMAGED;
        switch (h.type) {
            case 'x':                           // applies to the next one
                r = read_text(text, sizeof text, e->size);
                if (r) return r;
                read_records(text, e, &size);
                continue;
            case 'L':                           // long name the GNU way
                r = read_text(e->name, sizeof e->name, e->size);
                if (r) return r;
                continue;
            case 'K': case 'g': case 'V':       // we do not need it
                r = skip(rounded(e->size));
                if (r) return r;
                continue;
        }
        break;
    }
    if (size >= 0) e->size = size;
    if (e->time == -1) e->time = number(h.time, 12);
    if (!e->name[0]) {
        // "ustar" with a final 0 has the prefix field, the GNU form does not
        int has_prefix = memcmp(h.magic, "ustar", 6) == 0 && h.prefix[0];
        snprintf(e->name, sizeof e->name, "%.*s%s%.100s",
                 has_prefix ? 155 : 0, h.prefix, has_prefix ? "/" : "", h.name);
    }
    size_t n = strlen(e->name);
    if ((e->type == 0 || e->type == '0') && n && e->name[n - 1] == '/')
        e->type = '5';                          // very old archives
    if (e->type == '1' || e->type == '2' || e->type == '5') e->size = 0;
    return 0;
}

static void show(const struct entry *e, const char *name)
{
    if (!verbose) {
        printf("%s\n", name);
        return;
    }
    uint16_t d, t;
    char date[11];
    time_to_fat(e->time, &d, &t);
    printf("%s %11ld  %s %02d:%02d  %s\n",
           e->type == '5' ? "<DIR>" : "     ", (long)e->size,
           nls_date(date, (d >> 9) + 1980, d >> 5 & 15, d & 31), t >> 11,
           t >> 5 & 63, name);
}

// Unpack one file. We report errors of this file ourselves, only those of the
// archive are returned
static int extract_file(const struct entry *e, const char *path)
{
    make_parents(path);
    int64_t out = bdos_call2(0x3C, (uint64_t)path, 0);
    if (out < 0) {
        complain(path, out == ERR_ACCESS ? _("Access denied")
                                         : _("cannot create"));
        return skip(rounded(e->size));
    }
    int64_t left = e->size;
    int error = 0, full = 0;
    while (left > 0 && !error) {
        size_t part = left < (int64_t)sizeof buffer ? left
                                                    : (int64_t)sizeof buffer;
        error = read_all(buffer, part);
        if (error > 0) error = PACK_SHORT;
        if (!error && (int64_t)bdos_call3(0x40, out, (uint64_t)buffer, part)
                      != (int64_t)part) {
            full = 1;
            error = PACK_FULL;
        }
        left -= part;
    }
    uint16_t d, t;
    time_to_fat(e->time, &d, &t);
    bdos_call3(0x57, out, d, t);
    if ((int64_t)bdos_call(0x3E, out) < 0 && !error) error = PACK_WRITE;
    if (error) {
        remove(path);                           // leave nothing half-finished
                                                // behind
        if (full) complain(path, _("does not fit on the disk any more"));
        return error;
    }
    return skip(rounded(e->size) - e->size);
}

static int wanted(char **args, const char *name)
{
    int any = 0;
    for (; *args; args++) {
        if (strcmp(*args, "-C") == 0) {
            if (args[1]) args++;
            continue;
        }
        any = 1;
        if (name_matches(*args, name)) return 1;
    }
    return !any;
}

static int read_archive(int handle, int extract, char **args)
{
    static struct entry e;
    char path[2 * PATH_SIZE], *name = path;
    int r, count = 0;

    // Put the target directory in front of every name
    path[0] = 0;
    for (char **a = args; extract && *a; a++)
        if (strcmp(*a, "-C") == 0 && a[1]) {
            snprintf(path, PATH_SIZE - 2, "%s", *++a);
            int n = strlen(path);
            if (n && path[n - 1] != '\\' && path[n - 1] != '/'
                && path[n - 1] != ':')
                strcpy(path + n, "\\");
            name = path + strlen(path);
        }

    archive = pack_reader(handle, formats);
    if (!archive) return PACK_MEMORY;
    while ((r = next_entry(&e)) == 0) {
        count++;
        if (name_from_archive(name, path + PATH_SIZE - name, e.name, -1) != 0) {
            // "./" is just the directory itself
            if (strcmp(e.name, "./") != 0 && strcmp(e.name, ".") != 0)
                complain(e.name, _("name not allowed, skipped"));
        } else if (wanted(args, name)) {
            if (!extract || verbose) {
                if (extract) printf("%s\n", name);
                else         show(&e, name);
            }
            if (!extract) {
                r = skip(rounded(e.size));
            } else if (e.type == '5') {
                make_parents(path);
                mkdir(path);
                if (access(path, 0) != 0)
                    complain(path, _("cannot create"));
            } else if (e.type != 0 && e.type != '0' && e.type != '7') {
                complain(name, _("not a regular file, skipped"));
                r = skip(rounded(e.size));
            } else if (keep && access(path, 0) == 0) {
                complain(name, _("already exists, skipped"));
                r = skip(rounded(e.size));
            } else {
                r = extract_file(&e, path);
            }
            if (r) break;
            continue;
        }
        if ((r = skip(rounded(e.size)))) break;
    }
    if (r == PACK_END) {
        // Read to the very end, the checksum is only there
        int64_t n;
        while ((n = pack_read(archive, buffer, sizeof buffer)) > 0)
            ;
        r = n;
    }
    int finish = pack_finish(archive);
    if (r == PACK_DAMAGED && count == 0) {
        complain(_("archive"), _("not a tar archive, or damaged"));
        return 0;
    }
    return r < 0 ? r : finish;
}

// ---- Command line ----

static int ends_with(const char *s, const char *end)
{
    size_t n = strlen(s), m = strlen(end);
    return n >= m && stricmp(s + n - m, end) == 0;
}

int main(int argc, char **argv)
{
    static char *args[70];
    const char *name = 0;
    char mode = 0;
    int count = 0;

    messages = stdout;
    for (int i = 1; i < argc; i++) {
        const char *o = argv[i];
        // The first parameter needs no dash in front
        if (i > 1 && (o[0] != '-' || o[1] == 0)) {
            args[count++] = argv[i];
            continue;
        }
        if (*o == '-') o++;
        for (; *o; o++)
            switch (*o) {
                case 'c': case 'x': case 't':
                    if (mode && mode != *o) return usage();
                    mode = *o;
                    break;
                case 'f':
                    if (i + 1 >= argc) return usage();
                    // It may also follow directly: -fgames.tar
                    if (argv[i][0] == '-' && o[1]) {
                        name = o + 1;
                        o += strlen(o) - 1;
                    } else {
                        name = argv[++i];
                        o = o[1] ? o : "f";
                    }
                    break;
                case 'C':
                    if (i + 1 >= argc) return usage();
                    args[count++] = "-C";
                    args[count++] = argv[++i];
                    break;
                case 'z': format = &pack_gzip;  break;
                case 'j': format = &pack_bzip2; break;
                case 'J': format = &pack_xz;    break;
                case 'v': verbose = 1;          break;
                case 'k': keep = 1;             break;
                case 'p': case 'a':             break;
                default:
                    if (*o < '1' || *o > '9') return usage();
                    level = *o - '0';
            }
    }
    args[count] = 0;
    if (!mode || !name) return usage();
    if (mode == 'c' && count == 0) {
        fprintf(stderr, _("tar: no files given\n"));
        return 2;
    }
    pack_catch_break();

    int piped = strcmp(name, "-") == 0;
    int64_t handle;
    if (mode == 'c') {
        for (int i = 0; formats[i] && !format; i++)
            if (ends_with(name, formats[i]->suffix)
                || ends_with(name, formats[i]->tar_suffix))
                format = formats[i];
        if (piped) messages = stderr;
        if (piped && isatty(HANDLE_OUT)) return usage();
        handle = piped ? HANDLE_OUT : (int64_t)bdos_call2(0x3C, (uint64_t)name, 0);
    } else {
        handle = piped ? HANDLE_IN
                       : (int64_t)bdos_call2(0x3D, (uint64_t)name, OPEN_READ);
    }
    if (handle < 0) {
        complain(name, mode == 'c' ? _("cannot create")
                                   : _("cannot open"));
        return 2;
    }

    int error = mode == 'c' ? create(piped ? 0 : name, handle, args)
                            : read_archive(handle, mode == 'x', args);
    if (!piped && (int64_t)bdos_call(0x3E, handle) < 0 && !error
        && mode == 'c')
        error = PACK_WRITE;
    if (error) {
        complain(piped ? _("archive") : name, pack_error(error));
        if (mode == 'c' && !piped) remove(name);
        return error == PACK_BREAK ? EXIT_BREAK : 2;
    }
    return failed;
}
