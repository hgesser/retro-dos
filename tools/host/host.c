// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// host.c: which addresses belong to a name?
//
// host name [server]

#include <libintl.h>
#include <netname.h>
#include <stdio.h>

#define MAX 16

int main(int argc, char **argv)
{
    uint8_t ip[MAX][4], server[1][4];
    char text[16];
    if (argc < 2 || argc > 3) {
        fprintf(stderr, _("Usage: host name [DNS server]\n"));
        return 2;
    }
    if (argc == 3) {
        int r = net_lookup(argv[2], server, 1, 0);
        if (r < 0) {
            fprintf(stderr, "host: %s: %s\n", argv[2], net_message(r));
            return 1;
        }
    }
    int n = net_lookup(argv[1], ip, MAX, argc == 3 ? server[0] : 0);
    if (n < 0) {
        fprintf(stderr, "host: %s: %s\n", argv[1], net_message(n));
        return 1;
    }
    for (int i = 0; i < n; i++)
        printf(_("%s has the address %s\n"), argv[1], net_format_ip(text, ip[i]));
    return 0;
}
