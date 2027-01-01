// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// iwlist.c: which WLANs are there?
//
// iwlist [scan]

#include <libintl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "cp437.h"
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

// Names come from strangers and may contain anything, also control characters. So only
// what can be seen is printed, and ? for the rest
static void print_name(const uint8_t *p, int size)
{
    while (size > 0) {
        unsigned c = *p, more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
        if (c >= 0x80) {
            c &= 0x3F >> more;
            if (more == 0 || c > 0x10FFFF || (int)more >= size) more = 0, c = '?';
            for (unsigned i = 1; i <= more; i++) {
                if ((p[i] & 0xC0) != 0x80) {
                    more = 0;
                    c    = '?';
                    break;
                }
                c = c << 6 | (p[i] & 0x3F);
            }
            if (c != '?') c = cp437_from_unicode(c);
        }
        putchar(c < 0x20 || c == 0x7F ? '?' : c);
        p    += more + 1;
        size -= more + 1;
    }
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
        if (w->name_length) print_name(w->name, w->name_length);
        else                printf(_("(hidden)"));
        putchar('\n');
    }
    return 0;
}
