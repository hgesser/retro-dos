// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// scp: copy files from and to another computer over an encrypted connection. The program
// is the one of Dropbear, see libs/dropbear. Here names get the form that it expects

#include <dir.h>
#include <errno.h>
#include <libintl.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../../libs/dropbear/retrodos/keys.h"
#include "timezone.h"

int scp_main(int argc, char **argv);    // in libs/dropbear/src/scp.c

#define WITH_VALUE "ciloFPS"            // these options are followed by something

static char **list;
static int    count;

static void add(char *s)
{
    if (count % 64 == 0) list = realloc(list, (count + 65) * sizeof *list);
    if (!list || !s) {
        fprintf(stderr, "scp: %s\n", strerror(ENOMEM));
        exit(1);
    }
    list[count++] = s;
    list[count] = 0;
}

// host:file, but not d:file. A host with a name of one letter needs user@
static const char *remote_file(const char *s)
{
    if (s[0] && s[1] == ':') return 0;
    if (*s == '[' || strstr(s, "@[")) {
        const char *end = strstr(s, "]:");
        return end ? end + 2 : 0;
    }
    size_t n = strcspn(s, ":/\\");
    return s[n] == ':' && n > 0 ? s + n + 1 : 0;
}

// d:\dir\file becomes /d:/dir/file, in UTF-8
static char *local_name(const char *s)
{
    char *name = malloc(3 * strlen(s) + 4), *to = name;
    if (!name) return 0;
    if (s[0] && s[1] == ':') {
        *to++ = '/';
        *to++ = *s++;
        *to++ = *s++;
        if (*s != '\\' && *s != '/') {  // in the current directory of the drive
            *to++ = '.';
            if (*s) *to++ = '/';
        }
    }
    for (; *s; s++) {
        if (*s == '\\') *to++ = '/';
        else            to += keys_utf8(to, *s);
    }
    *to = 0;
    return name;
}

static int compare(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static void add_local(const char *s)
{
    struct ffblk f;
    size_t start = strlen(s);
    while (start > 0 && !strchr("\\/:", s[start - 1])) start--;
    if (!strpbrk(s, "*?") || findfirst(s, &f, FA_DIREC) != 0) {
        add(local_name(s));             // scp reports that it does not exist
        return;
    }
    int first = count;
    do {
        char path[MAXPATH + MAXFILE];
        if (strcmp(f.ff_name, ".") == 0 || strcmp(f.ff_name, "..") == 0) continue;
        snprintf(path, sizeof path, "%.*s%s", (int)start, s, f.ff_name);
        add(local_name(path));
    } while (findnext(&f) == 0);
    qsort(list + first, count - first, sizeof *list, compare);
}

// Every connection needs an ssh of its own, but there can only be one in a program. So
// with several remote files this program starts itself for each of them
static int run_each(int argc, char **argv, int first)
{
    int errors = 0;
    for (int i = first; i < argc - 1; i++) {
        char line[512] = "-d";
        size_t n = 2;
        for (int k = 1; k < argc; k++) {
            if (k >= first && k != i && k != argc - 1) continue;
            const char *quote = strchr(argv[k], ' ') ? "\"" : "";
            n += snprintf(line + n, sizeof line - n, " %s%s%s", quote, argv[k], quote);
            if (n >= sizeof line) {
                fprintf(stderr, _("scp: the command is too long\n"));
                return 1;
            }
        }
        if (run_program(argv[0], line, 0) != 0 || bdos_call(0x4D, 0) != 0) errors = 1;
    }
    return errors;
}

int main(int argc, char **argv)
{
    int first = 1;                      // name of a file
    while (first < argc && argv[first][0] == '-' && argv[first][1]) {
        const char *s = argv[first++] + 1;
        if (strcmp(s, "-") == 0) break;
        while (*s && !strchr(WITH_VALUE, *s)) s++;
        if (*s && !s[1]) first++;
    }

    int remote = 0;
    for (int i = first; i < argc; i++) {
        const char *file = remote_file(argv[i]);
        if (!file) continue;
        if (i < argc - 1) remote++;
        const char *at = strchr(argv[i], '@');
        if ((!at || at >= file) && !getenv("USER")) {
            fprintf(stderr,
                    _("scp: with which user name? Write USER@HOST:FILE, or set USER\n"));
            return 1;
        }
    }
    if (remote > 0 && argc - first > 2) return run_each(argc, argv, first);
    if (argc - first >= 2 && !remote && !remote_file(argv[argc - 1])) {
        fprintf(stderr, _("scp: one of the files has to be on another computer, "
                          "HOST:FILE\n"));
        return 1;
    }

    for (int i = 0; i < argc; i++) {
        if (i < first || remote_file(argv[i])) add(argv[i]);
        else if (i == argc - 1)                add(local_name(argv[i]));
        else                                   add_local(argv[i]);
    }
    timezone_read("scp");
    return scp_main(count, list);
}
