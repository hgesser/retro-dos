// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// wpa.h: our side of WPA2 with a password. We and the access point show each other that
// we know it, and agree on the keys for the packets. Some WLAN chips do that themselves,
// for the others it is here. Only with AES, and nothing in here ever prints a key

#pragma once
#include <stdint.h>

#define WPA_KEY 16

struct wpa {
    uint8_t  master[32];            // from password and name of the network
    uint8_t  our_address[6], address[6];    // the other one is the access point
    uint8_t  their_number[32], our_number[32];      // random, only used once
    uint8_t  keys[48];              // for checking, for encrypting keys, for packets
    uint8_t  next_keys[48];         // not confirmed by the access point yet
    uint8_t  counter[8];            // of the last message that was really from it
    uint8_t  group_key[WPA_KEY];    // for packets to everybody
    uint32_t group_index;
    int      have_next, have_counter, have_keys, have_group;
};

// What the chip has to tell the access point while connecting
#define WPA_OFFER 22
extern const uint8_t wpa_offer[WPA_OFFER];

// Before every connection. password: 8 to 63 characters, or 64 hexadecimal digits. Takes
// some milliseconds
void wpa_start(struct wpa *w, const uint8_t our_address[6], const char *password,
               const uint8_t *name, uint32_t name_length);

// A packet of type WPA_PACKET has arrived. Returns what to do, in this order:
#define WPA_PACKET   0x888E
#define WPA_ANSWER   1              // send answer, answer_size bytes
#define WPA_PAIR_KEY 2              // use &keys[32] for packets to and from address
#define WPA_GROUP    4              // use group_key with the number group_index
#define WPA_ANSWER_MAX 160
int wpa_receive(struct wpa *w, const uint8_t *packet, uint32_t size,
                uint8_t *answer, uint32_t *answer_size);
