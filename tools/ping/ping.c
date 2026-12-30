// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// ping.c: does a device answer, and how fast?
//
// ping [-n count] [-l size] address

#include <libintl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"
#include "ip.h"

#define TIMEOUT 1000            // milliseconds
#define PAUSE   1000000         // microseconds from one packet to the next

static uint64_t micros(void)
{
    uint64_t t, frequency;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(t));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return t / frequency * 1000000 + t % frequency * 1000000 / frequency;
}

static int parse_number(const char *s, unsigned *n)
{
    char rest;
    return s && *s >= '0' && *s <= '9' && sscanf(s, "%6u%c", n, &rest) == 1;
}

int main(int argc, char **argv)
{
    struct ping p = { .size = 32, .timeout = TIMEOUT };
    unsigned count = 4;
    int i = 1, ok = 1;

    for (; ok && i < argc && argv[i][0] == '-'; i += 2) {
        if (strcmp(argv[i], "-n") == 0)
            ok = parse_number(argv[i + 1], &count) && count > 0;
        else if (strcmp(argv[i], "-l") == 0)
            ok = parse_number(argv[i + 1], &p.size) && p.size <= PING_MAX;
        else
            ok = 0;
    }
    if (!ok || i != argc - 1 || !parse_ip(argv[i], p.ip)) {
        fprintf(stderr, _("Usage: ping [-n count] [-l size] address\n"
                          "The size can be up to %u bytes\n"), PING_MAX);
        return 2;
    }

    unsigned answers = 0, shortest = 0, longest = 0;
    uint64_t sum = 0;
    for (unsigned n = 0; n < count; n++) {
        uint64_t start = micros();
        int64_t r = (int64_t)bdos_call(0x10D, (uint64_t)&p);
        if (r == 0) {
            printf(_("Answer from %s: %u bytes, %u.%02u ms, TTL %u\n"), argv[i],
                   p.received, p.time / 1000, p.time % 1000 / 10, p.ttl);
            if (answers == 0 || p.time < shortest) shortest = p.time;
            if (p.time > longest) longest = p.time;
            sum += p.time;
            answers++;
        } else if (r == ERR_NO_ANSWER) {
            printf(_("No answer from %s\n"), argv[i]);
        } else {
            fprintf(stderr, _("ping: no connection, see ipconfig\n"));
            return 1;
        }
        fflush(stdout);
        while (n + 1 < count && micros() - start < PAUSE)
            bdos_call(0x0B, 0);         // Ctrl-C ends the program
    }

    printf(_("%u sent, %u answered\n"), count, answers);
    if (answers) {
        unsigned average = sum / answers;
        printf(_("Shortest %u.%02u ms, longest %u.%02u ms, average %u.%02u ms\n"),
               shortest / 1000, shortest % 1000 / 10, longest / 1000,
               longest % 1000 / 10, average / 1000, average % 1000 / 10);
    }
    return answers == 0;
}
