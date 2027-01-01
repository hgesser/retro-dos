// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wlanconf.h: which WLANs may we use, and with which password?

#pragma once
#include <stdint.h>

#define WLAN_NETWORKS 16

struct wlan_login {
    uint8_t  name[32];
    uint32_t name_length;
    char     password[65];      // 8 to 63 characters, or the key itself as 64 hexadecimal
                                // digits. "" = open network
    int32_t  priority;          // higher ones first
};

struct wlan_config {
    char     country[3];        // two capital letters, "" = not known
    uint32_t count;
    struct wlan_login networks[WLAN_NETWORKS];      // in the order to try them
};

// Read a text like wpa_supplicant.conf on Linux, size bytes. What it does not understand
// is a message with the number of the line, but never with its text: there could be a
// password in it
void wlan_read_config(struct wlan_config *config, const char *text, uint32_t size);
