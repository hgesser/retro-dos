// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wpa_cli.c: read wpa_supplicant.conf again, without a restart
//
// wpa_cli reconfigure

#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "devices.h"

int main(int argc, char **argv)
{
    if (argc != 2 || strcmp(argv[1], "reconfigure") != 0) {
        fprintf(stderr, _("Usage: wpa_cli reconfigure\n"));
        return 2;
    }
    struct wlan_state w;
    if ((int64_t)bdos_call(0x12F, 0) != 0 ||
        (int64_t)bdos_call(0x12E, (uint64_t)&w) != 0) {
        fprintf(stderr, _("wpa_cli: WLAN is not ready, see dmesg -f wlan\n"));
        return 1;
    }
    // Every network gets a chance, then the kernel makes a pause
    if (w.state == NET_TRYING) printf("%s\n", _("is connecting ..."));
    while (w.state == NET_TRYING) {
        uint64_t pause = net_micros();
        while (net_micros() - pause < 100000)
            bdos_call(0x0B, 0);         // Ctrl-C ends the program
        if ((int64_t)bdos_call(0x12E, (uint64_t)&w) != 0) {
            fprintf(stderr, _("wpa_cli: WLAN is not ready, see dmesg -f wlan\n"));
            return 1;
        }
    }
    if (w.state != NET_UP) {
        fprintf(stderr, _("wpa_cli: no connection: %s\n"), net_wlan_reason(w.error));
        return 1;
    }
    char name[33];
    printf(_("Connected to %s\n"), net_wlan_name(name, w.name, w.name_length));
    return 0;
}
