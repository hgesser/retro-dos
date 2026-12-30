// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// zip.c: create and change ZIP archives
//
// zip [-rjqd] [-0 to -9] archive file ...
//
// An existing archive is extended. The new one is created in a file of its own
// next to it and only replaces the old one when everything has worked

#include <dir.h>
#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>
#include "bdos.h"
#include "names.h"
#include "pack.h"
#include "zip.h"

static struct zip z;
static int recurse = 0, junk = 0, quiet = 0, delete = 0, failed = 0;
static int level = 6;
static uint8_t buffer[65536];

static int usage(void)
{
    fprintf(stderr,
        _("Usage: zip [-rjqd] [-0 to -9] archive file ...\n"
          "  -r  with subdirectories        -j  names without directories\n"
          "  -d  delete files from the archive\n"
          "  -q  show nothing               -0  do not pack, -9  small\n"));
    return 2;
}

static void complain(const char *name, const char *text)
{
    fflush(stdout);
    fprintf(stderr, "zip: %s: %s\n", name, text);
    failed = 1;
}

static int64_t position(int handle)
{
    return bdos_call3(0x42, handle, 0, SEEK_FROM_POS);
}

static void go_to(int handle, int64_t pos)
{
    bdos_call3(0x42, handle, pos, SEEK_FROM_START);
}

// Copy an entry and its data unchanged from the old archive
static int copy_entry(int from, int to, struct zip_entry *e)
{
    int64_t data = zip_data(from, e), left = e->packed;
    if (data < 0) return PACK_DAMAGED;
    int64_t offset = position(to);
    e->flags &= ~0x0008;                // we have the sizes in the header
    if (zip_write_local(to, e) != 0) return PACK_FULL;
    go_to(from, data);
    while (left > 0) {
        int64_t n = left < (int64_t)sizeof buffer ? left
                                                  : (int64_t)sizeof buffer;
        if (pack_break()) return PACK_BREAK;
        if ((int64_t)bdos_call3(0x3F, from, (uint64_t)buffer, n) != n)
            return PACK_READ;
        if ((int64_t)bdos_call3(0x40, to, (uint64_t)buffer, n) != n)
            return PACK_FULL;
        left -= n;
    }
    e->offset = offset;
    return 0;
}

// PACK_..., we report errors on opening ourselves
static int add_file(int to, const struct found *f, const char *name)
{
    int is_dir = f->attr & FA_DIREC;
    int64_t in = -1, offset = position(to);
    if (!is_dir) {
        in = bdos_call2(0x3D, (uint64_t)f->path, OPEN_READ);
        if (in < 0) {
            complain(f->path, _("cannot open"));
            return 0;
        }
    }
    struct zip_entry *e = zip_add(&z);
    if (!e || !(e->name = malloc(strlen(name) + 1))) {
        if (e) z.count--;
        if (in >= 0) bdos_call(0x3E, in);
        return PACK_MEMORY;
    }
    strcpy(e->name, name);
    for (const char *c = name; *c; c++) if (*c & 0x80) e->flags |= ZIP_UTF8;
    e->attr    = f->attr;
    e->made_by = 20;                    // version 2.0, file system FAT
    if (e->flags & ZIP_UTF8) {
        // The unzip of macOS always takes names from FAT for CP437. So here we
        // pretend to be Unix and also give its permissions
        e->made_by |= 3 << 8;
        e->attr    |= (is_dir ? 040755u : 0100644u) << 16;
    }
    e->needs   = 20;
    e->method  = is_dir || f->size == 0 || level == 0 ? ZIP_STORED
                                                      : ZIP_DEFLATE;
    e->date    = f->date;
    e->time    = f->time;
    e->offset  = offset;

    // We only know checksum and size afterwards, then we write the header again
    if (!quiet) printf("  %s", f->path + f->skip);
    if (zip_write_local(to, e) != 0) {
        if (in >= 0) bdos_call(0x3E, in);
        return PACK_FULL;
    }
    int error = 0;
    if (in >= 0) {
        struct pack_info info = { .level = level, .size = f->size };
        struct pack_file *p = pack_writer(to, e->method ? &pack_deflate : 0,
                                          &info);
        int64_t n = 0, size = 0;
        uint32_t crc = crc32(0, 0, 0);
        if (!p) error = PACK_MEMORY;
        while (!error && (n = bdos_call3(0x3F, in, (uint64_t)buffer,
                                         sizeof buffer)) > 0) {
            crc   = crc32(crc, buffer, n);
            size += n;
            error = pack_write(p, buffer, n);
        }
        if (n < 0 && !error) error = PACK_READ;
        if (p) {
            int r = pack_finish(p);
            if (!error) error = r;
        }
        bdos_call(0x3E, in);
        int64_t stop = position(to);
        e->crc    = crc;
        e->size   = size;
        e->packed = stop - offset - ZIP_LOCAL_SIZE - strlen(name);
        if (!error && stop >= 0xFFFFFFFF) error = PACK_FULL;
        if (!error) {
            go_to(to, offset);
            if (zip_write_local(to, e) != 0) error = PACK_WRITE;
            go_to(to, stop);
        }
    }
    if (!quiet && is_dir)      printf("\n");
    else if (!quiet && !error) printf(" (%d%%)\n", e->size
             ? (int)(100 - (int64_t)e->packed * 100 / e->size) : 0);
    return error;
}

static int find_entry(const char *name)
{
    for (int i = 0; i < z.count; i++)
        if (!z.list[i].deleted && stricmp(z.list[i].name, name) == 0) return i;
    return -1;
}

int main(int argc, char **argv)
{
    struct names files = { 0 };
    char archive[PATH_SIZE], temp[PATH_SIZE + 8];
    char name[ARCHIVE_NAME];
    int first = 1, error = 0, changed = 0;

    for (; first < argc && argv[first][0] == '-'; first++)
        for (const char *o = argv[first] + 1; *o; o++)
            switch (*o) {
                case 'r': recurse = 1; break;
                case 'j': junk = 1;    break;
                case 'q': quiet = 1;   break;
                case 'd': delete = 1;  break;
                default:
                    if (*o < '0' || *o > '9') return usage();
                    level = *o - '0';
            }
    if (argc - first < 2) return usage();
    if (strlen(argv[first]) > PATH_SIZE - 16) return usage();
    strcpy(archive, argv[first++]);
    if (!strchr(name_last(archive), '.')) strcat(archive, ".zip");

    // Next to it, so that it only needs to be renamed in the end
    int n = name_last(archive) - archive;
    snprintf(temp, sizeof temp, "%.*szip0.$$$", n, archive);
    for (; access(temp, 0) == 0; temp[n + 3]++)
        if (temp[n + 3] == '9') {
            complain(temp, _("already exists"));
            return 2;
        }

    // What was in it
    int64_t old = -1;
    if (access(archive, 0) == 0) {
        old = bdos_call2(0x3D, (uint64_t)archive, OPEN_READ);
        int r = old < 0 ? ZIP_BAD : zip_read(old, &z);
        if (r != 0) {
            complain(archive, zip_error(r));
            return 2;
        }
    } else if (delete) {
        complain(archive, _("not found"));
        return 2;
    }
    int kept = z.count;

    if (delete) {
        for (int i = first; i < argc; i++) {
            int any = 0;
            for (int k = 0; k < kept; k++) {
                char local[PATH_SIZE];
                struct zip_entry *e = &z.list[k];
                if (e->deleted
                    || name_from_archive(local, sizeof local, e->name,
                                         e->flags & ZIP_UTF8 ? 1 : -1) != 0
                    || !name_matches(argv[i], local))
                    continue;
                if (!quiet) printf(_("  %s deleted\n"), local);
                e->deleted = any = 1;
            }
            if (!any) complain(argv[i], _("is not in the archive"));
            changed |= any;
        }
    } else {
        for (int i = first; i < argc; i++) {
            int found = names_find(&files, "", argv[i], recurse);
            if (found < 0) {
                complain(argv[i], pack_error(PACK_MEMORY));
                return 2;
            }
            if (found == 0) complain(argv[i], recurse ? _("File not found")
                       : _("no file found (directories only with -r)"));
        }
        // New entries replace old ones of the same name
        for (int i = 0; i < files.count; i++) {
            struct found *f = &files.list[i];
            if (name_same_file(archive, f->path)
                || (junk && (f->attr & FA_DIREC))) {
                f->path[0] = 0;
                continue;
            }
            if (junk) f->skip = name_last(f->path) - f->path;
            name_to_archive(name, f->path + f->skip);
            if (f->attr & FA_DIREC) strcat(name, "/");
            int same = find_entry(name);
            if (same >= 0) z.list[same].deleted = 1;
            changed = 1;
        }
    }
    if (!changed) {
        if (old >= 0) bdos_call(0x3E, old);
        return failed ? failed : 1;
    }

    pack_catch_break();
    int64_t out = bdos_call2(0x3C, (uint64_t)temp, 0);
    if (out < 0) {
        complain(temp, _("cannot create"));
        return 2;
    }
    for (int i = 0; i < kept && !error; i++)
        if (!z.list[i].deleted) error = copy_entry(old, out, &z.list[i]);
    for (int i = 0; i < files.count && !error; i++) {
        const struct found *f = &files.list[i];
        if (!f->path[0]) continue;
        name_to_archive(name, f->path + f->skip);
        if (f->attr & FA_DIREC) strcat(name, "/");
        if (find_entry(name) >= 0) {
            if (!(f->attr & FA_DIREC))
                complain(f->path, _("duplicate name, skipped"));
            continue;
        }
        error = add_file(out, f, name);
    }
    if (!error && zip_write_end(out, &z) != 0) error = PACK_FULL;
    if ((int64_t)bdos_call(0x3E, out) < 0 && !error) error = PACK_WRITE;
    if (old >= 0) bdos_call(0x3E, old);

    if (!error && ((old >= 0 && remove(archive) != 0)
                   || rename(temp, archive) != 0)) {
        complain(archive, _("cannot replace"));
        // If the old one is already gone, the new one must not disappear as
        // well
        if (access(archive, 0) != 0) return 2;
        remove(temp);
        return 2;
    }
    if (error) {
        remove(temp);
        printf("\n");
        complain(archive, pack_error(error));
        return error == PACK_BREAK ? EXIT_BREAK : 2;
    }
    return failed;
}
