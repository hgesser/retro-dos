// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// dir.c: directories, paths and starting programs

#include <dir.h>
#include <errno.h>
#include <io.h>
#include <process.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

static int result(int64_t r)
{
    return r < 0 ? __set_errno(r) : 0;
}

// Copy what was found, skip what is not wanted
static int take(struct ffblk *f, int64_t r)
{
    while (r == 0) {
        const struct find_data *d = &f->ff_data;
        if (!(d->attr & (FA_DIREC | FA_HIDDEN) & ~f->ff_wanted)) {
            f->ff_attrib = d->attr;
            f->ff_ftime  = d->time;
            f->ff_fdate  = d->date;
            f->ff_fsize  = d->size;
            strcpy(f->ff_name, d->name);
            return 0;
        }
        r = bdos_call(0x4F, (uint64_t)&f->ff_data);
    }
    return __set_errno(r);
}

int findfirst(const char *pattern, struct ffblk *f, int attr)
{
    f->ff_wanted = attr;
    return take(f, bdos_call2(0x4E, (uint64_t)pattern, (uint64_t)&f->ff_data));
}

int findnext(struct ffblk *f)
{
    return take(f, bdos_call(0x4F, (uint64_t)&f->ff_data));
}

static void copy_part(char *dst, const char *from, const char *to, int size)
{
    if (!dst) return;
    int n = to - from < size - 1 ? to - from : size - 1;
    memcpy(dst, from, n);
    dst[n] = 0;
}

int fnsplit(const char *path, char *drive, char *dir, char *name, char *ext)
{
    int found = 0;
    const char *p = path;
    if (p[0] && p[1] == ':') p += 2;
    copy_part(drive, path, p, MAXDRIVE);
    if (p != path) found |= DRIVE;

    const char *file = p;
    for (const char *s = p; *s; s++)
        if (*s == '\\' || *s == '/') file = s + 1;
    if (strcmp(file, ".") == 0 || strcmp(file, "..") == 0)
        file += strlen(file);                   // these are directories
    copy_part(dir, p, file, MAXDIR);
    if (file != p) found |= DIRECTORY;

    const char *end = file + strlen(file);
    const char *dot = strrchr(file, '.');
    if (!dot) dot = end;
    copy_part(name, file, dot, MAXFILE);
    copy_part(ext, dot, end, MAXEXT);
    if (dot != file) found |= FILENAME;
    if (dot != end)  found |= EXTENSION;
    if (strpbrk(file, "*?")) found |= WILDCARDS;
    return found;
}

void fnmerge(char *path, const char *drive, const char *dir,
             const char *name, const char *ext)
{
    snprintf(path, MAXPATH, "%s%s%s%s", drive ? drive : "", dir ? dir : "",
             name ? name : "", ext ? ext : "");
}

int getdisk(void)
{
    return bdos_call(0x19, 0);
}

int setdisk(int drive)
{
    return bdos_call(0x0E, drive);
}

char *getcwd(char *buf, int size)
{
    char path[3 + PATH_SIZE] = "?:\\";
    path[0] = 'A' + getdisk();
    if (bdos_call2(0x47, 0, (uint64_t)&path[3]) != 0) return 0;
    if ((int)strlen(path) >= size) {
        errno = ERANGE;
        return 0;
    }
    return strcpy(buf, path);
}

int chdir(const char *path) { return result(bdos_call(0x3B, (uint64_t)path)); }
int mkdir(const char *path, ...) { return result(bdos_call(0x39, (uint64_t)path)); }
int rmdir(const char *path) { return result(bdos_call(0x3A, (uint64_t)path)); }

int setattr(const char *path, int attr)
{
    return result(bdos_call2(0x7143, (uint64_t)path, attr));
}

int unlink(const char *path)
{
    return remove(path);
}

int access(const char *path, int mode)
{
    int64_t attr = bdos_call(0x43, (uint64_t)path);
    if (attr < 0) return __set_errno(attr);
    return mode & 2 && attr & FA_RDONLY ? __set_errno(ERR_ACCESS) : 0;
}

int isatty(int handle)
{
    return bdos_call(0x44, handle) == 1;
}

int spawnl(int, const char *program, const char *arg0, ...)
{
    char line[256] = "";
    if (!program) return __set_errno(ERR_NOT_FOUND);
    va_list args;
    va_start(args, arg0);
    for (const char *s = arg0; s && (s = va_arg(args, const char *)); ) {
        if (strlen(line) + strlen(s) + 2 > sizeof line) break;
        if (*line) strcat(line, " ");
        strcat(line, s);
    }
    va_end(args);
    fflush(0);
    int64_t error = run_program(program, line, 0);
    if (error) return __set_errno(error);
    return bdos_call(0x4D, 0);
}
