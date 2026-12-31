// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ssh: work on another computer over an encrypted connection. The program is Dropbear,
// see libs/dropbear

#include <libintl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cli_main(int argc, char **argv);    // in libs/dropbear/src/cli-main.c

// Is there a host, but nobody to log in as? DOS does not know who we are
static int user_missing(int argc, char **argv)
{
    static const char with_value[] = "ipolWKIMcmbQ";
    const char *host = 0;
    if (getenv("USER")) return 0;
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (a[0] != '-') {
            if (host) break;            // the command
            host = a;
            continue;
        }
        for (a++; *a; a++) {
            if (*a == 'l') return 0;
            if (!strchr(with_value, *a)) continue;
            if (!a[1]) i++;
            break;
        }
    }
    return host && !strchr(host, '@');
}

int main(int argc, char **argv)
{
    if (user_missing(argc, argv)) {
        fprintf(stderr, _("ssh: with which user name? Write ssh USER@HOST, or set USER\n"));
        return 1;
    }
    argv[0] = "ssh";
    return cli_main(argc, argv);
}
