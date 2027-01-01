// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ipconfig.c: show the network adapters

#include <libintl.h>
#include <netname.h>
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

static const char *reason(uint32_t error)
{
    switch (error) {
        case WLAN_NO_CONFIG: return _("no network in wpa_supplicant.conf");
        case WLAN_NOT_FOUND: return _("network not found");
        case WLAN_PASSWORD:  return _("is the password right?");
        case WLAN_REFUSED:   return _("the network refuses the connection");
        default:             return _("none");
    }
}

// The lines that are different for a WLAN
static void show_wlan(const struct net_info *net)
{
    struct wlan_state w;
    char name[33];
    if ((int64_t)bdos_call(0x12E, (uint64_t)&w) != 0) return;
    if (w.name_length) {
        printf("  %-12s %s", _("Name"), net_wlan_name(name, w.name, w.name_length));
        if (w.signal) printf(", %d dBm", (int)w.signal);
        printf("\n");
    }
    printf("  %-12s ", _("Connection"));
    if (w.state == NET_UP)          printf(_("%u Mbit/s\n"), net->speed);
    else if (w.state == NET_TRYING) printf("%s\n", _("is connecting ..."));
    else                            printf("%s\n", reason(w.error));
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

        if (net.phy_address == NET_WLAN) {
            show_wlan(&net);
            if (net.state != NET_UP || n > 0) continue;     // n > 0: the cable is in use
        } else {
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
        }

        show_ip(_("IP address"), net.ip);
        show_ip(_("Netmask"), net.mask);
        show_ip(_("Router"), net.gateway);
        // Those from resolv.conf, otherwise the one from DHCP
        uint8_t dns[3][4] = { 0 };
        int servers = net_dns_servers(dns, 3);
        for (int i = 0; i == 0 || i < servers; i++)
            show_ip(i ? "" : _("DNS server"), dns[i]);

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
