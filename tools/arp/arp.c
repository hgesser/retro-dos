// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// arp.c: which network adapter has an IP address?
//
// arp            the addresses we know so far
// arp address    ask on the network, a name also works

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

static int show_table(void)
{
    struct arp_entry e;
    unsigned n = 0;
    int64_t r;
    for (; (r = (int64_t)bdos_call2(0x10B, n, (uint64_t)&e)) == 0; n++) {
        char ip[16];
        printf("%-15s  %02x:%02x:%02x:%02x:%02x:%02x\n", net_format_ip(ip, e.ip), e.mac[0], e.mac[1],
               e.mac[2], e.mac[3], e.mac[4], e.mac[5]);
    }
    if (r == ERR_NETWORK) {
        fprintf(stderr, _("arp: no network adapter found\n"));
        return 1;
    }
    if (n == 0) printf(_("No addresses known yet\n"));
    return 0;
}

int main(int argc, char **argv)
{
    struct arp_entry e;
    if (argc == 1) return show_table();
    if (argc != 2) {
        fprintf(stderr, _("Usage: arp [address or name]\n"));
        return 2;
    }
    uint8_t ip[1][4];
    int found = net_lookup(argv[1], ip, 1, 0);
    if (found < 0) {
        fprintf(stderr, "arp: %s: %s\n", argv[1], net_message(found));
        return 1;
    }
    memcpy(e.ip, ip[0], 4);
    int64_t r = (int64_t)bdos_call(0x10C, (uint64_t)&e);
    if (r == ERR_NO_ANSWER) {
        printf(_("No answer from %s\n"), argv[1]);
        return 1;
    }
    if (r != 0) {
        fprintf(stderr, _("arp: no connection, see ipconfig\n"));
        return 1;
    }
    printf(_("%s has the address %02x:%02x:%02x:%02x:%02x:%02x\n"), argv[1],
           e.mac[0], e.mac[1], e.mac[2], e.mac[3], e.mac[4], e.mac[5]);
    return 0;
}
