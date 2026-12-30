// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// netname.h: names on the network. For UDP itself see kernel/devices.h
//
// The files in a:\dos\etc have the same names and contents as in /etc on Linux:
//   hosts         addresses and names, looked up first
//   resolv.conf   nameserver, search and domain. Without a nameserver we take the
//                 one that DHCP has told us
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#include <stdio.h>

#define NET_CONFIG "a:\\dos\\etc\\"

// Errors, as well as ERR_NETWORK, ERR_NO_ANSWER, ERR_NOT_FOUND and ERR_INVALID
#define NET_NO_SERVER -100      // we do not know a DNS server
#define NET_FAILED    -101      // the DNS server could not help

// Find the addresses of a name, or read an address like "192.168.1.1". Returns how
// many there are (at most max), or an error. server = ask only this DNS server,
// usually 0
int net_lookup(const char *name, uint8_t (*ip)[4], int max, const uint8_t *server);
int net_parse_ip(const char *s, uint8_t *ip);       // 0 = not an address
char *net_format_ip(char *buf, const uint8_t *ip);  // needs 16 characters
int net_dns_servers(uint8_t (*ip)[4], int max);     // returns how many
const char *net_message(int error);                 // in the language of the user
// Next line of a configuration file with words in it, without comments (#). Returns
// the number of words, 0 = end of file
#define NET_WORDS 16
int net_config_line(FILE *f, char *line, int size, char **words);
uint64_t net_micros(void);          // microseconds since some moment
uint64_t net_random(void);          // hard to guess, but not for encryption

#ifdef __cplusplus
}
#endif
