// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wget.c: fetch a file from a web server
//
// wget [-q] [-O file] [--no-check-certificate] address
//   -q  show nothing except errors
//   -O  name of the file, an existing one is overwritten. "-" = output
//   --no-check-certificate  with https, do not make sure that it is the right server

#include <ctype.h>
#include <fcntl.h>
#include <io.h>
#include <libintl.h>
#include <netname.h>
#include <nls.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "http.h"
#include "stream.h"

#define FILE_MAX 0xFFFFFFFFll           // more is not possible with FAT32

static uint8_t data[128 * 1024];

static int hex(char c)
{
    return isdigit((unsigned char)c) ? c - '0'
           : isxdigit((unsigned char)c) ? tolower(c) - 'a' + 10 : -1;
}

// Last part of the path, "%20" means a space. Characters that cannot be in a file
// name become "_"
static void name_from_path(char *name, size_t room, const char *path)
{
    size_t length = strcspn(path, "?"), start = length, n = 0;
    while (start > 0 && path[start - 1] != '/') start--;
    for (size_t i = start; i < length && n < room - 1; i++) {
        int c = (unsigned char)path[i];
        if (c == '%' && i + 2 < length && hex(path[i + 1]) >= 0
            && hex(path[i + 2]) >= 0) {
            c = hex(path[i + 1]) << 4 | hex(path[i + 2]);
            i += 2;
        }
        name[n++] = c < ' ' || c > 0x7E || strchr("\\/:*?\"<>|", c) ? '_' : c;
    }
    while (n > 0 && (name[n - 1] == '.' || name[n - 1] == ' ')) n--;
    name[n] = 0;
    if (n == 0) snprintf(name, room, "index.html");
}

// 1234567 -> "1,234,567"
static const char *grouped(char *text, uint64_t n)
{
    char digits[24];
    int length = snprintf(digits, sizeof digits, "%llu", (unsigned long long)n);
    char *to = text;
    for (int i = 0; i < length; i++) {
        if (i > 0 && (length - i) % 3 == 0) *to++ = nls_thousands();
        *to++ = digits[i];
    }
    *to = 0;
    return text;
}

static void show_progress(uint64_t bytes, uint64_t time, int last)
{
    char text[32], speed[32];
    int64_t size = http_size();
    if (size > 0) printf("%3u%%  ", (unsigned)(bytes * 100 / size));
    printf(_("%s bytes, %s KB/s"), grouped(text, bytes),
           grouped(speed, time ? bytes * 1000000 / 1024 / time : 0));
    // The next output goes over it
    printf(last ? "   \n" : "   \r");
    fflush(stdout);
}

static int fetch(int handle, const char *name, int quiet)
{
    uint64_t bytes = 0, start = net_micros(), shown = start;
    int n;
    do {
        // Collect some before writing, that is faster
        unsigned filled = 0;
        do {
            n = http_read(&data[filled], sizeof data - filled);
            if (n > 0) filled += n;
        } while (n > 0 && filled < sizeof data);
        if (bytes + filled > FILE_MAX && handle != 1) {
            fprintf(stderr, _("wget: the file is too large for the drive\n"));
            return 1;
        }
        if (filled && write(handle, data, filled) != (ssize_t)filled) {
            fprintf(stderr, _("wget: cannot write to %s, is the drive full?\n"),
                    name);
            return 1;
        }
        bytes += filled;
        if (!quiet && n > 0 && net_micros() - shown > 250000 && isatty(1)) {
            shown = net_micros();
            show_progress(bytes, shown - start, 0);
        }
    } while (n > 0);
    if (n < 0) {
        fprintf(stderr, _("wget: %s is not complete\n"), name);
        return 1;
    }
    if (!quiet) show_progress(bytes, net_micros() - start, 1);
    return 0;
}

int main(int argc, char **argv)
{
    static struct url url;
    static char name[200];
    int quiet = 0, overwrite = 0, i = 1, ok = 1;
    for (; ok && i < argc && argv[i][0] == '-'; i++) {
        if (strcmp(argv[i], "-q") == 0) {
            quiet = 1;
        } else if (strcmp(argv[i], "--no-check-certificate") == 0) {
            stream_no_check();
        } else if (strcmp(argv[i], "-O") == 0 && i + 1 < argc
                   && strlen(argv[i + 1]) < sizeof name) {
            strcpy(name, argv[++i]);
            overwrite = 1;
        } else {
            ok = 0;
        }
    }
    if (!ok || i != argc - 1) {
        fprintf(stderr, _("Usage: wget [-q] [-O file] [--no-check-certificate] address\n"
                          "  -q  show nothing except errors\n"
                          "  -O  name of the file, \"-\" = output\n"
                          "  --no-check-certificate  accept any server\n"));
        return 2;
    }
    if (!url_parse(&url, argv[i])) return 1;
    int output = strcmp(name, "-") == 0;
    if (output) quiet = 1;
    if (!*name) name_from_path(name, sizeof name, url.path);
    if (!overwrite && access(name, 0) == 0) {
        fprintf(stderr, _("wget: %s already exists, use -O to overwrite it\n"), name);
        return 1;
    }

    // Create the file only now, so that an error does not destroy the old one
    if (http_open(&url) < 0) return 1;
    if (!output && http_size() > FILE_MAX) {
        fprintf(stderr, _("wget: the file is too large for the drive\n"));
        return 1;
    }
    int handle = output ? 1 : open(name, O_WRONLY | O_CREAT | O_TRUNC);
    if (handle < 0) {
        fprintf(stderr, _("wget: cannot create %s\n"), name);
        return 1;
    }
    if (!quiet) printf(_("Saving as %s\n"), name);
    int result = fetch(handle, name, quiet);
    if (!output && close(handle) != 0) result = 1;
    http_close();
    return result;
}
