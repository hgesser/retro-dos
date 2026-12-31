// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// unix.c: what NetSurf expects from Unix
//
// NetSurf only knows paths with slashes that begin at a common root, and it separates
// several of them by colons. So it gets to see these:
//
//     /A:/dir/file       A:\dir\file
//     /netsurf/file      file in the directory next to netsurf.com
//     /etc/file          file in \dos\etc
//
// The names are in UTF-8 there and in CP437 here. Every access to a file passes through
// the functions __wrap_..., the linker takes care of that (--wrap in build.mk). Paths
// that do not begin with a slash stay as they are

#include <ctype.h>
#include <dirent.h>
#include <dir.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <io.h>
#include <limits.h>
#include <netname.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <zlib.h>
#include "cp437.h"
#include "iconv.h"
#include "unix.h"

// ---- Paths ----

static char resources[PATH_MAX];

void unix_set_resources(const char *path)
{
    snprintf(resources, sizeof resources, "%s", path);
}

int unix_is_dos_path(const char *s)
{
    return isalpha((unsigned char)s[0]) && s[1] == ':' && (s[2] == '\\' || s[2] == '/');
}

static int convert(const char *to, const char *from, const char *in, char *out, size_t size)
{
    size_t in_left = strlen(in), out_left = size - 1;
    char *source = (char *)in;
    iconv_t cd = iconv_open(to, from);
    if (cd == (iconv_t)-1) return -1;
    int error = iconv(cd, &source, &in_left, &out, &out_left) == (size_t)-1;
    iconv_close(cd);
    *out = 0;
    return error ? -1 : 0;
}

// Returns 0 if there cannot be such a file
static const char *dos_path(const char *path, char *buf)
{
    if (path[0] == '~') return 0;           // home directory of the user
    if (path[0] != '/') return path;
    while (path[1] == '/') path++;
    const char *start = "";
    path++;
    if (strncmp(path, "netsurf/", 8) == 0 || strcmp(path, "netsurf") == 0) {
        start = resources;
        path += path[7] ? 8 : 7;
    } else if (strncmp(path, "etc/", 4) == 0) {
        start = NET_CONFIG;
        path += 4;
    } else if (!isalpha((unsigned char)path[0]) || path[1] != ':') {
        return 0;
    }
    size_t n = strlen(start);
    memcpy(buf, start, n);
    if (convert("CP437", "UTF-8", path, buf + n, PATH_MAX - n) != 0) return 0;
    for (char *s = buf; *s; s++)
        if (*s == '/') *s = '\\';
    n = strlen(buf);
    // The root directory needs the backslash, others must not have one
    if (n == 2) strcpy(buf + 2, "\\");
    else if (n > 3 && buf[n - 1] == '\\') buf[n - 1] = 0;
    return buf;
}

char *unix_path_to_url(const char *path, const char *charset)
{
    static const char hex[] = "0123456789ABCDEF";
    char full[PATH_MAX], text[PATH_MAX * 3];
    if (!unix_is_dos_path(path)) {
        // getcwd() returns the root directory as "A:\"
        char drive[3] = "";
        if (isalpha((unsigned char)path[0]) && path[1] == ':') return 0;
        if (!getcwd(full, sizeof full)) return 0;
        size_t n = strlen(full);
        memcpy(drive, full, 2);
        if (path[0] == '\\' || path[0] == '/')
            snprintf(full, sizeof full, "%s%s", drive, path);
        else
            snprintf(full + n, sizeof full - n, "%s%s", full[n - 1] == '\\' ? "" : "\\",
                     path);
        path = full;
    }
    if (convert("UTF-8", charset, path, text, sizeof text) != 0) return 0;
    char *url = malloc(sizeof FILE_URL + 3 * strlen(text));
    if (!url) return 0;
    char *d = url + strlen(strcpy(url, FILE_URL));
    for (const char *s = text; *s; s++) {
        unsigned char c = *s;
        if (c == '\\') *d++ = '/';
        else if (isalnum(c) || strchr("/:-_.~!()+,=@", c)) *d++ = c;
        else {
            *d++ = '%';
            *d++ = hex[c >> 4];
            *d++ = hex[c & 15];
        }
    }
    *d = 0;
    return url;
}

// ---- Texts ----

const char *unix_message(const char *text)
{
    static char utf8[1000];
    size_t n = 0;
    for (const unsigned char *s = (const unsigned char *)text; *s && n < sizeof utf8 - 4; s++) {
        unsigned c = *s < 0x80 ? *s : cp437_to_unicode(*s);
        if (c < 0x80) {
            utf8[n++] = c;
        } else if (c < 0x800) {
            utf8[n++] = 0xC0 | c >> 6;
            utf8[n++] = 0x80 | (c & 0x3F);
        } else {
            utf8[n++] = 0xE0 | c >> 12;
            utf8[n++] = 0x80 | (c >> 6 & 0x3F);
            utf8[n++] = 0x80 | (c & 0x3F);
        }
    }
    utf8[n] = 0;
    return utf8;
}

// ---- Files ----

#define WITH_PATH(call, error)                          \
    char buf[PATH_MAX];                                 \
    if (!(path = dos_path(path, buf))) {                \
        errno = ENOENT;                                 \
        return error;                                   \
    }                                                   \
    return call

FILE *__real_fopen(const char *path, const char *mode);
int   __real_open(const char *path, int flags, ...);
int   __real_stat(const char *path, struct stat *s);
int   __real_access(const char *path, int mode);
int   __real_unlink(const char *path);
int   __real_remove(const char *path);
int   __real_mkdir(const char *path);
int   __real_rmdir(const char *path);
DIR  *__real_opendir(const char *path);
struct dirent *__real_readdir(DIR *d);

FILE *__wrap_fopen(const char *path, const char *mode)
{
    WITH_PATH(__real_fopen(path, mode), 0);
}

int __wrap_open(const char *path, int flags, ...) { WITH_PATH(__real_open(path, flags), -1); }
int __wrap_stat(const char *path, struct stat *s) { WITH_PATH(__real_stat(path, s), -1); }
int __wrap_access(const char *path, int mode)     { WITH_PATH(__real_access(path, mode), -1); }
int __wrap_unlink(const char *path)               { WITH_PATH(__real_unlink(path), -1); }
int __wrap_remove(const char *path)               { WITH_PATH(__real_remove(path), -1); }
int __wrap_mkdir(const char *path)                { WITH_PATH(__real_mkdir(path), -1); }
int __wrap_rmdir(const char *path)                { WITH_PATH(__real_rmdir(path), -1); }
DIR *__wrap_opendir(const char *path)             { WITH_PATH(__real_opendir(path), 0); }

struct dirent *__wrap_readdir(DIR *d)
{
    static struct dirent entry;
    struct dirent *e = __real_readdir(d);
    // Leave out what does not fit after the conversion
    while (e && convert("UTF-8", "CP437", e->d_name, entry.d_name, sizeof entry.d_name) != 0)
        e = __real_readdir(d);
    return e ? &entry : 0;
}

// NetSurf reads its texts with zlib, but ours are not compressed
gzFile gzopen(const char *path, const char *mode)       { return (gzFile)fopen(path, mode); }
char  *gzgets(gzFile f, char *buf, int size)            { return fgets(buf, size, (FILE *)f); }
int    gzclose(gzFile f)                                { return fclose((FILE *)f); }

// ---- The rest ----

int gettimeofday(struct timeval *tv, void *zone)
{
    (void)zone;
    uint64_t now = net_micros();
    tv->tv_sec = now / 1000000;
    tv->tv_usec = now % 1000000;
    return 0;
}

// Our paths are always complete
char *realpath(const char *path, char *result)
{
    if (!result) return strdup(path);
    snprintf(result, PATH_MAX, "%s", path);
    return result;
}

// Only for IPv4, NetSurf asks whether a name is an IPv6 address
int inet_pton(int family, const char *s, void *address)
{
    return family == AF_INET && net_parse_ip(s, address);
}

int uname(struct utsname *u)
{
    *u = (struct utsname){ "Retro-DOS", "retrodos", "1", "1", "aarch64" };
    return 0;
}

char *optarg;
int   optind = 1;

int getopt_long(int argc, char **argv, const char *letters, const struct option *options,
                int *index)
{
    (void)options;
    (void)index;
    if (optind >= argc || argv[optind][0] != '-' || !argv[optind][1]) return -1;
    char *arg = argv[optind++];
    const char *found = strchr(letters, arg[1]);
    if (!found || arg[1] == ':') return '?';
    if (found[1] != ':') return arg[1];
    if (arg[2])             optarg = arg + 2;
    else if (optind < argc) optarg = argv[optind++];
    else                    return '?';
    return arg[1];
}
