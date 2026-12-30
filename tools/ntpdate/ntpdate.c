// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ntpdate.c: set the clock from the network
//
// ntpdate [-q] [-w seconds] [server ...]
//   -q  only show the time
//   -w  wait so long for the connection, for autoexec.bat
//
// Without a server we take those from a:\dos\etc\ntp.conf. The protocol is SNTP
// (RFC 4330). It only knows UTC, but the clock of a DOS computer shows local time.
// So we need the time zone: from the variable TZ or the file a:\dos\etc\TZ

#include <libintl.h>
#include <netname.h>
#include <nls.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bdos.h"
#include "timezone.h"

#define NTP_PORT    123
#define NTP_SIZE    48
#define NTP_1970    2208988800u     // seconds from 1900 to 1970
#define TIMEOUT     2000            // milliseconds for an answer
#define ADDRESSES   4               // try so many of one server
#define SERVERS     8
#define CABLE_TIME  5               // seconds until the cable is recognized

static int query_only;

// ---- Network ----

// Wait until we have an address. 0 = OK, otherwise it has told why not
static int wait_for_network(unsigned seconds)
{
    static const uint8_t none[4];
    uint64_t start = net_micros();
    int told = 0;
    for (;;) {
        struct net_info info;
        if ((int64_t)bdos_call2(0x10A, 0, (uint64_t)&info) != 0) {
            fprintf(stderr, _("ntpdate: no network adapter found\n"));
            return 1;
        }
        if (info.state == NET_UP && memcmp(info.ip, none, 4) != 0) return 0;
        uint64_t passed = (net_micros() - start) / 1000000;
        if (info.state != NET_UP && (passed >= CABLE_TIME || passed >= seconds)) {
            fprintf(stderr, _("ntpdate: the network cable is not connected\n"));
            return 1;
        }
        if (passed >= seconds) {
            fprintf(stderr, _("ntpdate: we have not received an IP address\n"));
            return 1;
        }
        if (!told) printf(_("Waiting for the network ...\n"));
        fflush(stdout);
        told = 1;
        uint64_t pause = net_micros();
        while (net_micros() - pause < 100000)
            bdos_call(0x0B, 0);         // Ctrl-C ends the program
    }
}

static uint32_t get32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
}

// Ask for the time, in hundredths of a second since 1970, UTC. 0 = no usable
// answer
static uint64_t ask(int socket, const uint8_t *ip)
{
    uint8_t question[NTP_SIZE] = { 4 << 3 | 3 };    // version 4, from a client
    uint8_t answer[NTP_SIZE];
    // The server repeats these 8 bytes. They should be our time, but it does not
    // look at them. With a random number nobody can send us a wrong answer blindly
    uint64_t mark = net_random();
    memcpy(&question[40], &mark, 8);

    struct udp_packet p = { .socket = socket, .port = NTP_PORT, .size = NTP_SIZE,
                            .data = question };
    memcpy(p.ip, ip, 4);
    uint64_t start = net_micros();
    if (bdos_call(0x10F, (uint64_t)&p) != 0) return 0;
    for (;;) {
        uint64_t passed = (net_micros() - start) / 1000;
        if (passed >= TIMEOUT) return 0;
        p.data = answer;
        p.size = sizeof answer;
        p.timeout = TIMEOUT - passed;
        if (bdos_call(0x110, (uint64_t)&p) != 0) return 0;
        uint64_t way = net_micros() - start;
        if (memcmp(p.ip, ip, 4) != 0 || p.port != NTP_PORT || p.size < NTP_SIZE
            || memcmp(&answer[24], &mark, 8) != 0) continue;

        // From a server whose own clock is right? Stratum 0 means: go away
        uint32_t seconds = get32(&answer[40]);
        if ((answer[0] & 7) != 4 || answer[0] >> 6 == 3 || answer[1] < 1
            || answer[1] > 15 || seconds == 0) return 0;
        // In 2036 the seconds start again at 0
        uint64_t time = seconds + (seconds < 0x80000000 ? 1ull << 32 : 0) - NTP_1970;
        // The answer has probably taken half of the time
        return time * 100 + ((uint64_t)get32(&answer[44]) * 100 >> 32)
               + way / 2 / 10000;
    }
}

// ---- Clock ----

static void read_timezone(void)
{
    char line[256], *words[NET_WORDS];
    const char *text = getenv("TZ");
    if (!text || !*text) {
        FILE *f = fopen(NET_CONFIG "TZ", "r");
        text = f && net_config_line(f, line, sizeof line, words) ? words[0] : 0;
        if (f) fclose(f);
    }
    if (text && !timezone_set(text))
        fprintf(stderr, _("ntpdate: time zone \"%s\" is not valid, using UTC\n"),
                text);
}

static int set_clock(uint64_t utc, const char *server)
{
    const char *zone;
    time_t seconds = utc / 100 + timezone_offset(utc / 100, &zone);
    const struct tm *t = gmtime(&seconds);
    struct date_time now = {
        .year = t->tm_year + 1900, .month = t->tm_mon + 1, .day = t->tm_mday,
        .hour = t->tm_hour, .minute = t->tm_min, .second = t->tm_sec,
        .hundredth = utc % 100
    };
    if (!query_only) {
        // Not close to midnight, otherwise the date could change in between
        struct date_time noon = { .hour = 12 };
        bdos_call(0x2D, (uint64_t)&noon);
        if (bdos_call(0x2B, (uint64_t)&now) != 0
            || bdos_call(0x2D, (uint64_t)&now) != 0) {
            fprintf(stderr, _("ntpdate: %s sends an impossible time\n"), server);
            return 1;
        }
    }
    char date[11];
    printf(_("Time from %s: %s, %02d:%02d:%02d %s\n"), server,
           nls_date(date, now.year, now.month, now.day), now.hour, now.minute,
           now.second, zone);
    return 0;
}

// 1 = done
static int try_server(int socket, const char *server)
{
    uint8_t ip[ADDRESSES][4];
    int n = net_lookup(server, ip, ADDRESSES, 0);
    if (n < 0) {
        fprintf(stderr, "ntpdate: %s: %s\n", server, net_message(n));
        return 0;
    }
    for (int i = 0; i < n; i++) {
        uint64_t utc = ask(socket, ip[i]);
        if (utc) return set_clock(utc, server) == 0;
    }
    fprintf(stderr, _("ntpdate: %s does not tell the time\n"), server);
    return 0;
}

int main(int argc, char **argv)
{
    static char names[SERVERS][256];
    unsigned seconds = 0;
    int i = 1, servers = 0;
    for (; i < argc && argv[i][0] == '-'; i++) {
        char rest;
        if (strcmp(argv[i], "-q") == 0) {
            query_only = 1;
        } else if (strcmp(argv[i], "-w") != 0 || ++i >= argc
                   || sscanf(argv[i], "%4u%c", &seconds, &rest) != 1) {
            fprintf(stderr, _("Usage: ntpdate [-q] [-w seconds] [server ...]\n"
                              "  -q  only show the time, do not set the clock\n"
                              "  -w  wait up to so many seconds for the network\n"));
            return 2;
        }
    }
    for (; i < argc && servers < SERVERS; i++)
        snprintf(names[servers++], sizeof names[0], "%s", argv[i]);
    if (servers == 0) {
        char line[512], *words[NET_WORDS];
        int n;
        FILE *f = fopen(NET_CONFIG "ntp.conf", "r");
        while (f && servers < SERVERS
               && (n = net_config_line(f, line, sizeof line, words)) > 0)
            if (n > 1 && (strcmp(words[0], "server") == 0
                          || strcmp(words[0], "pool") == 0))
                snprintf(names[servers++], sizeof names[0], "%s", words[1]);
        if (f) fclose(f);
    }
    if (servers == 0) {
        fprintf(stderr, _("ntpdate: no server in %s\n"), NET_CONFIG "ntp.conf");
        return 1;
    }

    if (wait_for_network(seconds) != 0) return 1;
    read_timezone();
    int socket = (int)bdos_call(0x10E, 0);
    if (socket < 0) {
        fprintf(stderr, "ntpdate: %s\n", net_message(socket));
        return 1;
    }
    for (i = 0; i < servers; i++)
        if (try_server(socket, names[i])) return 0;
    return 1;
}
