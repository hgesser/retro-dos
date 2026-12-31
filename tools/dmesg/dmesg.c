// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// dmesg.c: show the messages of the kernel
//
// dmesg [-x] [-l level,...] [-f subsystem,...]

#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "log.h"
#include "util.h"

// The names are the same in every language, because they are also typed
static const char *const levels[] = {
    [LOG_NOTICE] = "notice", [LOG_VERBOSE] = "verbose",
    [LOG_WARN]   = "warn",   [LOG_CRIT]    = "crit"
};
#define LEVELS (sizeof levels / sizeof *levels)

static const char *color(uint32_t level)
{
    if (!isatty(HANDLE_OUT)) return "";
    return level == LOG_CRIT ? "\x1b[1;31m" : level == LOG_WARN ? "\x1b[1;33m" : "";
}

// Fetch the next name from "usb,network", 0 = there is none
static int next_name(char *name, int size, const char **list)
{
    const char *s = *list;
    int n = 0;
    while (*s == ',') s++;
    if (!*s) return 0;
    for (; *s && *s != ','; s++)
        if (n < size - 1) name[n++] = *s;
    name[n] = 0;
    *list = s;
    return 1;
}

static int in_list(const char *list, const char *wanted)
{
    char name[32];
    while (next_name(name, sizeof name, &list))
        if (equal(name, wanted)) return 1;
    return 0;
}

// Only levels that exist? 0 = no, reports that itself
static int check_levels(const char *list)
{
    char name[32];
    while (next_name(name, sizeof name, &list)) {
        unsigned i = 0;
        while (i < LEVELS && !equal(name, levels[i])) i++;
        if (i == LEVELS) {
            fprintf(stderr, _("dmesg: unknown level %s\n"), name);
            return 0;
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *only_levels = 0, *only_subsystems = 0;
    int show_level = 0, ok = 1;

    for (int i = 1; ok && i < argc; i++) {
        if (strcmp(argv[i], "-x") == 0)
            show_level = 1;
        else if (strcmp(argv[i], "-l") == 0 && i + 1 < argc)
            only_levels = argv[++i];
        else if (strcmp(argv[i], "-f") == 0 && i + 1 < argc)
            only_subsystems = argv[++i];
        else
            ok = 0;
    }
    if (!ok) {
        fprintf(stderr, _("Usage: dmesg [-x] [-l level,...] [-f subsystem,...]\n"
                          "Levels: notice, verbose, warn, crit\n"));
        return 2;
    }
    if (only_levels && !check_levels(only_levels)) return 2;

    struct log_entry e;
    int64_t next = 0;
    int shown = 0;
    while ((next = bdos_call2(0x120, next, (uint64_t)&e)) >= 0) {
        const char *level = e.level < LEVELS ? levels[e.level] : "?";
        if (only_levels && !in_list(only_levels, level)) continue;
        if (only_subsystems && !in_list(only_subsystems, e.subsystem)) continue;
        const char *start = color(e.level);
        printf("%s[%5u.%06u] ", start, (unsigned)(e.time / 1000000),
               (unsigned)(e.time % 1000000));
        if (show_level) printf("%-7s ", level);
        printf("%s: %s%s\n", e.subsystem, e.text, *start ? "\x1b[0m" : "");
        shown++;
    }
    return shown ? 0 : 1;
}
