// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// iwlist.c: which WLANs are there?
//
// iwlist [scan]

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "devices.h"

#define MAX_NETWORKS 64
static struct wlan_network networks[MAX_NETWORKS];

// The strongest one first
static int compare(const void *a, const void *b)
{
    const struct wlan_network *x = a, *y = b;
    return (x->signal < y->signal) - (x->signal > y->signal);
}

static const char *security(uint32_t s)
{
    int enterprise = s & WLAN_ENTERPRISE;
    switch (s & (WLAN_WPA | WLAN_WPA2 | WLAN_WPA3)) {
        case WLAN_WPA:                        return enterprise ? "WPA-EAP" : "WPA";
        case WLAN_WPA | WLAN_WPA2:            return enterprise ? "WPA/WPA2-EAP" : "WPA/WPA2";
        case WLAN_WPA2:                       return enterprise ? "WPA2-EAP" : "WPA2";
        case WLAN_WPA2 | WLAN_WPA3:           return enterprise ? "WPA2/WPA3-EAP" : "WPA2/WPA3";
        case WLAN_WPA | WLAN_WPA2 | WLAN_WPA3: return enterprise ? "WPA/2/3-EAP" : "WPA/2/3";
        case 0:                               break;
        default:                              return enterprise ? "WPA3-EAP" : "WPA3";
    }
    if (s & WLAN_OWE)       return "OWE";
    if (s & WLAN_ENCRYPTED) return "WEP";
    return _("open");
}

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "scan") != 0)) {
        fprintf(stderr, _("Usage: iwlist [scan]\n"));
        return 2;
    }
    int64_t n = (int64_t)bdos_call2(0x12D, (uint64_t)networks, MAX_NETWORKS);
    if (n == ERR_NETWORK) {
        fprintf(stderr, _("iwlist: WLAN is not ready, see dmesg -f wlan\n"));
        return 1;
    }
    if (n < 0) {
        fprintf(stderr, _("iwlist: the search has failed, see dmesg -f wlan\n"));
        return 1;
    }
    if (n == 0) {
        printf(_("No networks found\n"));
        return 0;
    }
    qsort(networks, n, sizeof *networks, compare);
    printf(_("Signal    Channel  GHz  Encryption       Address            Name\n"));
    for (int i = 0; i < n; i++) {
        const struct wlan_network *w = &networks[i];
        const uint8_t *a = w->address;
        printf("%4d dBm  %7u  %s  %-15s  %02x:%02x:%02x:%02x:%02x:%02x  ", (int)w->signal,
               w->channel, w->channel > 14 ? "5  " : "2.4", security(w->security),
               a[0], a[1], a[2], a[3], a[4], a[5]);
        char name[33];
        printf("%s\n", w->name_length ? net_wlan_name(name, w->name, w->name_length)
                                      : _("(hidden)"));
    }
    return 0;
}
