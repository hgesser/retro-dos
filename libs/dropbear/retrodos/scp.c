// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// scp.c: the part of Unix that only scp needs: files with names in UTF-8, options and
// patterns

#include <dir.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <string.h>
#include <sys/stat.h>
#include "cp437.h"
#include "keys.h"
#include "process.h"
#include "scp.h"
#include "terminal.h"
#include "timezone.h"
#include "unix.h"

// Here these are the ones of our C library
#undef open
#undef stat
#undef fstat
#undef access
#undef mkdir
#undef opendir
#undef readdir
#undef fprintf

// ---- Files ----

// Names come from another computer. Characters that have a meaning here must not get
// into them, above all the backslash
int scp_path(char *dos, size_t size, const char *path)
{
    size_t n = 0, start = 0;            // start of this part of the path
    if (path[0] == '/' && path[1] && path[2] == ':') {
        if (size < 4) return 0;
        dos[n++] = path[1];
        dos[n++] = ':';
        path += 3;
        start = n;
        if (!*path) dos[n++] = '\\';    // scp has removed it
    }
    uint32_t state = 0;
    for (;; path++) {
        if (*path == '/' || !*path) {
            // DOS would leave out dots and spaces at the end, ".. " must not become ".."
            size_t length = n - start;
            if (length > 0 && strchr(". ", dos[n - 1]) && !(length == 1 && dos[start] == '.')
                && !(length == 2 && dos[start] == '.' && dos[start + 1] == '.'))
                dos[n - 1] = '_';
            if (!*path) break;
        }
        char c;
        if (terminal_convert(&c, path, 1, &state) == 0) continue;
        if (n + 1 >= size) return 0;
        if (*path == '/') {
            start = n;
            if (n > 0 && dos[n - 1] == '\\') continue;
            c = '\\';
            start++;
        } else if ((uint8_t)c < ' ' || strchr("\\/:*?\"<>|", c)) {
            c = '_';
        }
        dos[n++] = c;
    }
    dos[n] = 0;
    return 1;
}

static const char *dos_path(const char *path)
{
    static char dos[PATH_SIZE];
    if (scp_path(dos, sizeof dos, path)) return dos;
    return "?";                         // is no valid name
}

#define DIRECTORY_FILE NO_FILE
static struct stat last;                // fstat() does not know the time

static int add_permissions(int result, struct stat *s)
{
    if (result == 0) s->st_mode |= S_ISDIR(s->st_mode) ? 0755 : 0644;
    s->st_mtime = timezone_to_utc(s->st_mtime);
    return result;
}

int scp_open(const char *path, int flags)
{
    const char *dos = dos_path(path);
    // Unix can open directories, scp then finds out what it is
    if (add_permissions(stat(dos, &last), &last) == 0 && S_ISDIR(last.st_mode)) {
        if ((flags & 3) == O_RDONLY) return DIRECTORY_FILE;
        errno = EACCES;
        return -1;
    }
    if (flags & O_CREAT) flags |= O_TRUNC;
    return open(dos, flags);
}

int scp_stat(const char *path, struct stat *s)
{
    return add_permissions(stat(dos_path(path), s), s);
}

int scp_fstat(int fd, struct stat *s)
{
    if (fd == DIRECTORY_FILE) {
        *s = last;
        return 0;
    }
    int result = add_permissions(fstat(fd, s), s);
    s->st_mtime = last.st_mtime;
    return result;
}

int scp_access(const char *path, int mode)
{
    return access(dos_path(path), mode);
}

int scp_mkdir(const char *path)
{
    return (mkdir)(dos_path(path));
}

DIR *scp_opendir(const char *path)
{
    return opendir(dos_path(path));
}

struct dirent *scp_readdir(DIR *d)
{
    static struct dirent utf8;
    struct dirent *e = readdir(d);
    if (!e) return 0;
    size_t n = 0;                       // if it gets too long, scp will not find the file
    for (const char *s = e->d_name; *s && n + 3 < sizeof utf8.d_name; s++)
        n += keys_utf8(utf8.d_name + n, *s);
    utf8.d_name[n] = 0;
    return &utf8;
}

int utimes(const char *path, const struct timeval times[2])
{
    int fd = open(dos_path(path), O_WRONLY);
    if (fd < 0) return 0;               // a directory: it keeps the time of the copy
    time_t local = timezone_to_local(times[1].tv_sec);
    struct tm t = *localtime(&local);
    if (t.tm_year >= 80)
        bdos_call3(0x57, fd, (t.tm_year - 80) << 9 | (t.tm_mon + 1) << 5 | t.tm_mday,
                   t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec / 2);
    return close(fd);
}

// ---- Messages to the other side ----

// scp does not use stdout, so this can be the sign for the other side
static int other_side = -1;

FILE *scp_fdopen(int fd, const char *mode)
{
    (void)mode;
    other_side = fd;                    // -1 = there is none yet
    return stdout;
}

int scp_fprintf(FILE *f, const char *format, ...)
{
    char text[1100], *s = text;
    va_list args;
    va_start(args, format);
    int n = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (n >= (int)sizeof text) n = sizeof text - 1;
    if (f == stdout) {
        if (other_side >= 0) write(other_side, text, n);
        return n;
    }
    if (n > 2 && s[0] == '/' && s[2] == ':') {      // show a path as the user knows it
        char *end = strstr(++s, ": ");
        for (char *c = s; end && c < end; c++)
            if (*c == '/') *c = '\\';
    }
    return fputs(s, f) < 0 ? -1 : n;
}

// ---- Options ----

char *optarg;
int   optind = 1;

int getopt(int argc, char *const *argv, const char *options)
{
    static const char *next = "";       // several options in one word
    if (!*next) {
        if (optind >= argc || argv[optind][0] != '-' || !argv[optind][1]) return -1;
        next = argv[optind++] + 1;
        if (strcmp(next, "-") == 0) {
            next = "";
            return -1;
        }
    }
    char c = *next++;
    const char *option = c == ':' ? 0 : strchr(options, c);
    if (!option) return '?';
    if (option[1] != ':') return c;
    if (!*next && optind >= argc) return '?';
    optarg = *next ? (char *)next : argv[optind++];
    next = "";
    return c;
}

// ---- Patterns ----

// Does c belong to the set after the [? Moves *p behind the ]. -1 = there is no ]
static int in_set(const char **p, char c)
{
    const char *s = *p;
    int not = *s == '!' || *s == '^', found = 0;
    s += not;
    for (const char *first = s; *s != ']' || s == first; s++) {
        if (*s == '\\' && s[1]) s++;
        if (!*s) return -1;
        char from = *s, to = from;
        if (s[1] == '-' && s[2] && s[2] != ']') {
            s += 2;
            if (*s == '\\' && s[1]) s++;
            to = *s;
        }
        if ((uint8_t)c >= (uint8_t)from && (uint8_t)c <= (uint8_t)to) found = 1;
    }
    *p = s + 1;
    return found != not;
}

int fnmatch(const char *pattern, const char *name, int flags)
{
    const char *star = 0, *retry = 0;   // the last * could stand for more
    (void)flags;
    while (*name) {
        const char *p = pattern;
        int fits;
        if (*p == '*') {
            star = ++pattern;
            retry = name;
            continue;
        }
        if (*p == '?') {
            fits = 1;
            p++;
        } else if (*p == '[') {
            const char *set = p + 1;
            fits = in_set(&set, *name);
            if (fits < 0) {             // a normal character
                fits = *name == '[';
                set = p + 1;
            }
            p = set;
        } else {
            if (*p == '\\' && p[1]) p++;
            fits = *p && *p == *name;
            p++;
        }
        if (fits) {
            pattern = p;
            name++;
        } else {
            if (!star) return 1;
            pattern = star;
            name = ++retry;
        }
    }
    while (*pattern == '*') pattern++;
    return *pattern != 0;
}
