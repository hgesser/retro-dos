// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ipconfig.c: show the network adapters

#include <libintl.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

static void show_ip(const char *name, const uint8_t *ip)
{
    static const uint8_t none[4];
    printf("  %-12s ", name);
    if (memcmp(ip, none, 4) == 0) printf("%s\n", _("none"));
    else printf("%u.%u.%u.%u\n", ip[0], ip[1], ip[2], ip[3]);
}

int main(int argc, char **argv)
{
    static struct net_info net;
    (void)argv;
    if (argc > 1) {
        fprintf(stderr, _("Usage: ipconfig\n"));
        return 2;
    }

    unsigned n = 0;
    for (; (int64_t)bdos_call2(0x10A, n, (uint64_t)&net) == 0; n++) {
        if (n) printf("\n");
        printf(_("Network adapter %u: %s\n"), n + 1, net.name);

        printf("  %-12s ", _("Address"));
        if (net.mac_known)
            printf("%02x:%02x:%02x:%02x:%02x:%02x\n", net.mac[0], net.mac[1],
                   net.mac[2], net.mac[3], net.mac[4], net.mac[5]);
        else
            printf("%s\n", _("unknown"));

        printf("  %-12s ", "PHY");
        if (net.state == NET_NO_PHY) {
            printf("%s\n", _("does not answer"));
            continue;
        }
        printf(_("%08x at address %u\n"), net.phy_id, net.phy_address);

        printf("  %-12s ", _("Connection"));
        if (net.state == NET_UP)
            printf(_("%u Mbit/s, %s\n"), net.speed,
                   net.full_duplex ? _("full duplex") : _("half duplex"));
        else
            printf("%s\n", _("none"));

        show_ip(_("IP address"), net.ip);
        show_ip(_("Netmask"), net.mask);
        show_ip(_("Router"), net.gateway);
        show_ip(_("DNS server"), net.dns);

        printf("  %-12s ", _("Packets"));
        printf(_("%u sent, %u received, %u damaged, %u dropped\n"), net.sent,
               net.received, net.damaged, net.dropped);
    }
    if (n == 0) {
        fprintf(stderr, _("ipconfig: no network adapter found\n"));
        return 1;
    }
    return 0;
}
