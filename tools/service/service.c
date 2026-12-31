// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// service.c: programs that start when somebody connects to a port
//
// service                              which ones are there?
// service <port> <program> [options]   add one
// service <port> off                   remove it

#include <io.h>
#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "devices.h"
#include "util.h"

#define MAX_PATH 260

// ---- Show ----

static void show_state(const struct service_info *s)
{
    printf("%5u  %-24s ", (unsigned)s->port,
           s->state == SERVICE_RUNS ? _("runs")
           : s->state == SERVICE_ENDS ? _("is ending") : _("waits"));
    printf("%s%s%s\n", s->program, *s->args ? " " : "", s->args);
    if (s->connected) {
        printf(_("       connected with %u.%u.%u.%u, port %u"),
               s->ip[0], s->ip[1], s->ip[2], s->ip[3], (unsigned)s->other_port);
        if (s->connected > 1)
            printf(_(" and %u more connections"), (unsigned)s->connected - 1);
        printf("\n");
    }
    if (s->waiting)
        printf(_("       connections waiting for the program: %u\n"),
               (unsigned)s->waiting);
    if (s->error)
        printf(_("       the program did not start the last time, see dmesg\n"));
}

static int show(void)
{
    struct service_info s;
    uint64_t n = 0;
    while ((int64_t)bdos_call2(0x127, n, (uint64_t)&s) == 0) {
        if (n++ == 0) printf(_(" Port  State                    Program\n"));
        show_state(&s);
    }
    if (n == 0) printf(_("There are no services, see \"man service\"\n"));
    return 0;
}

// ---- Add and remove ----

static int is_file(const char *path)
{
    int64_t h = bdos_call2(0x3D, (uint64_t)path, 0);
    if (h < 0) return 0;
    bdos_call(0x3E, h);
    return 1;
}

// As COMMAND.COM does it: "x" is x.com here or in one of the directories of PATH
static int find_program(char *path, const char *name)
{
    char file[MAX_PATH];
    const char *last = name;
    for (const char *s = name; *s; s++)
        if (*s == '\\' || *s == '/' || *s == ':') last = s + 1;
    if (snprintf(file, sizeof file, "%s%s", name, strchr(last, '.') ? "" : ".com")
        >= (int)sizeof file) return 0;
    strcpy(path, file);
    if (is_file(path)) return 1;
    if (last != name) return 0;

    const char *p = getenv("PATH");
    while (p && *p) {
        int n = strcspn(p, ";");
        int slash = n && p[n - 1] != '\\' && p[n - 1] != ':';
        if (n && snprintf(path, MAX_PATH, "%.*s%s%s", n, p, slash ? "\\" : "", file)
                 < MAX_PATH && is_file(path)) return 1;
        p += n;
        if (*p) p++;
    }
    return 0;
}

// One line for the program, words with spaces get their quotation marks back
static int join(char *line, int size, char **words)
{
    int n = 0;
    *line = 0;
    for (; *words; words++) {
        const char *quote = !**words || strpbrk(*words, " \t") ? "\"" : "";
        n += snprintf(line + n, size - n, "%s%s%s%s", n ? " " : "", quote, *words,
                      quote);
        if (n >= size) return 0;
    }
    return 1;
}

static int failed(unsigned port, const char *text)
{
    fprintf(stderr, _("service: port %u: %s\n"), port, text);
    return 1;
}

static int add(unsigned port, char **words)
{
    char path[MAX_PATH], args[SERVICE_ARGS];
    if (!find_program(path, words[0])) {
        fprintf(stderr, _("service: cannot find the program %s\n"), words[0]);
        return 1;
    }
    if (!join(args, sizeof args, words + 1))
        return failed(port, _("the options are too long"));
    struct service s = { .port = port, .program = path, .args = args };
    switch ((int64_t)bdos_call(0x126, (uint64_t)&s)) {
        case 0:            return 0;
        case ERR_EXISTS:   return failed(port, _("there is a service already, first "
                                                 "remove it with \"off\""));
        case ERR_ACCESS:   return failed(port, _("another program is using it"));
        case ERR_TOO_MANY: return failed(port, _("there are too many services or "
                                                 "connections"));
        case ERR_NETWORK:  return failed(port, _("there is no network adapter"));
        case ERR_DEVICE:   return failed(port, _("the second processor core is not "
                                                 "running, see dmesg"));
        default:           return failed(port, _("the service cannot be added"));
    }
}

static int off(unsigned port)
{
    struct service s = { .port = port };
    int64_t error = bdos_call(0x126, (uint64_t)&s);
    if (error == ERR_NOT_FOUND) return failed(port, _("there is no service"));
    if (error == ERR_ACCESS)
        return failed(port, _("the program does not react. The service disappears "
                              "when it ends"));
    return error != 0;
}

int main(int argc, char **argv)
{
    if (argc == 1) return show();
    char *end;
    unsigned long port = strtoul(argv[1], &end, 10);
    if (argc < 3 || *end || argv[1][0] == '-' || port < 1 || port > 65535) {
        fprintf(stderr, _("Usage: service [port program [options]]\n"
                          "       service port off\n"));
        return 2;
    }
    return argc == 3 && equal(argv[2], "off") ? off(port) : add(port, argv + 2);
}
