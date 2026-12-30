// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// arp.c: ask on the network who has an IP address
//
// arp [-s own address] address
//
// Without -s we ask like a device that does not have an address of its own yet
// (RFC 5227), so it cannot disturb anyone

#include <libintl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

#define ADAPTER 0
#define TRIES   3

// The packet as it is on the cable. All numbers have the highest byte first
struct arp {
    uint8_t to[6], from[6];
    uint8_t type[2];            // 0806h = ARP
    uint8_t kind[6];            // Ethernet and IPv4, lengths of the addresses
    uint8_t operation[2];       // 1 = question, 2 = answer
    uint8_t sender_mac[6], sender_ip[4];
    uint8_t target_mac[6], target_ip[4];
};
_Static_assert(sizeof(struct arp) == 42, "packet has gaps");

static const uint8_t arp_type[2] = { 0x08, 0x06 };
static const uint8_t arp_kind[6] = { 0, 1, 0x08, 0x00, 6, 4 };

static uint8_t packet[2048];

static int parse_ip(const char *s, uint8_t *ip)
{
    unsigned part[4];
    char rest;
    if (sscanf(s, "%3u.%3u.%3u.%3u%c", &part[0], &part[1], &part[2], &part[3],
               &rest) != 4) return 0;
    for (int i = 0; i < 4; i++) {
        if (part[i] > 255) return 0;
        ip[i] = part[i];
    }
    return 1;
}

static uint64_t micros(void)
{
    uint64_t t, frequency;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(t));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return t / frequency * 1000000 + t % frequency * 1000000 / frequency;
}

static int64_t receive(void)
{
    return (int64_t)bdos_call3(0x10C, ADAPTER, (uint64_t)packet, sizeof packet);
}

int main(int argc, char **argv)
{
    static struct net_info net;
    struct arp ask = { 0 };
    int first = 1;

    if (argc == 4 && strcmp(argv[1], "-s") == 0
        && parse_ip(argv[2], ask.sender_ip)) first = 3;
    if (argc != first + 1 || !parse_ip(argv[first], ask.target_ip)) {
        fprintf(stderr, _("Usage: arp [-s own address] address\n"));
        return 2;
    }
    const char *target = argv[first];

    if ((int64_t)bdos_call2(0x10A, ADAPTER, (uint64_t)&net) != 0) {
        fprintf(stderr, _("arp: no network adapter found\n"));
        return 1;
    }
    if (net.state != NET_UP || !net.mac_known) {
        fprintf(stderr, _("arp: the network is not connected\n"));
        return 1;
    }

    memset(ask.to, 0xFF, 6);                    // to everyone
    memcpy(ask.from, net.mac, 6);
    memcpy(ask.sender_mac, net.mac, 6);
    memcpy(ask.type, arp_type, sizeof ask.type);
    memcpy(ask.kind, arp_kind, sizeof ask.kind);
    ask.operation[1] = 1;

    // Packets have been waiting since boot, nobody else reads them yet
    for (int i = 0; i < 2000 && receive() > 0; i++)
        ;

    unsigned others = 0;
    for (int i = 0; i < TRIES; i++) {
        uint64_t start = micros();
        if ((int64_t)bdos_call3(0x10B, ADAPTER, (uint64_t)&ask, sizeof ask) != 0) {
            fprintf(stderr, _("arp: cannot send\n"));
            return 1;
        }
        while (micros() - start < 1000000) {
            int64_t size = receive();
            if (size <= 0) {
                bdos_call(0x0B, 0);             // Ctrl-C ends the program
                continue;
            }
            uint64_t us = micros() - start;
            struct arp answer;
            memcpy(&answer, packet, sizeof answer);
            if (size < (int64_t)sizeof answer
                || memcmp(answer.type, arp_type, 2) != 0
                || answer.operation[1] != 2
                || memcmp(answer.sender_ip, ask.target_ip, 4) != 0) {
                others++;
                continue;
            }
            const uint8_t *m = answer.sender_mac;
            printf(_("%s has the address %02x:%02x:%02x:%02x:%02x:%02x"
                     " (%u.%02u ms)\n"), target, m[0], m[1], m[2], m[3], m[4],
                   m[5], (unsigned)(us / 1000), (unsigned)(us % 1000 / 10));
            return 0;
        }
    }
    printf(_("No answer from %s, %u other packets received\n"), target, others);
    return 1;
}
