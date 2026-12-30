// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sniffer.c: shows the packets that go over the network adapter
//
// sniffer [options] [filter]     see usage() and README.md
//
// The files have the format pcap of tcpdump and Wireshark:
// https://www.ietf.org/archive/id/draft-ietf-opsawg-pcap-04.html

#include <ctype.h>
#include <io.h>
#include <keyboard.h>
#include <libintl.h>
#include <netname.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bdos.h"
#include "decode.h"
#include "timezone.h"

#define PACKET_MAX 65536            // largest one in a file
#define TERMS      16
#define ADDRESSES  8                // of one name

static uint8_t data[PACKET_MAX];
static int hex = 0, quiet = 0;
static FILE *out = NULL;
static const char *out_name;
static unsigned long limit = 0;     // stop after so many packets, 0 = never
static unsigned long shown = 0;

static void usage(void)
{
    fprintf(stderr, _(
        "Usage: sniffer [options] [filter]\n"
        "  -x        show the contents, too    -n count  stop after so many packets\n"
        "  -w file   write to a file for Wireshark (pcap)\n"
        "  -r file   show the packets of such a file\n"
        "  -s size   keep only so many bytes of each packet\n"
        "  -q        do not show packets, only write them\n"
        "  -run command   capture while this command runs, show it afterwards.\n"
        "                 This must be the last option, after the filter\n"
        "Filter: arp ip ip6 icmp tcp udp dns dhcp, port number, host address or name.\n"
        "Several must all be true, \"not\" reverses the next one: tcp not port 80\n"));
    exit(2);
}

// ---- Filter ----

static struct term {
    int not;
    enum { TYPE, PROTOCOL, PORT, HOST } what;
    int value, other;               // two are possible, ANY = only one
    int addresses;
    uint8_t address[ADDRESSES][4];
} terms[TERMS];
static int term_count = 0;

static const struct {
    const char *name;
    int what, value, other;
} words[] = {
    { "arp",  TYPE, 0x0806, ANY },   { "ip",   TYPE, 0x0800, ANY },
    { "ip6",  TYPE, 0x86DD, ANY },   { "icmp", PROTOCOL, 1, 58 },
    { "tcp",  PROTOCOL, 6, ANY },    { "udp",  PROTOCOL, 17, ANY },
    { "dns",  PORT, 53, 5353 },      { "dhcp", PORT, 67, 68 },
};

static int number(const char *s, unsigned long max, unsigned long *n)
{
    char *end;
    if (!s || !isdigit((unsigned char)*s) || strlen(s) > 9) return 0;
    *n = strtoul(s, &end, 10);
    return !*end && *n > 0 && *n <= max;
}

// Reads one part of the filter, returns how many words it had
static int read_term(char **argv)
{
    int used = 0;
    struct term t = { .other = ANY };
    while (argv[used] && (strcmp(argv[used], "not") == 0 || strcmp(argv[used], "and") == 0))
        if (strcmp(argv[used++], "not") == 0) t.not = !t.not;
    const char *word = argv[used], *value = word ? argv[used + 1] : NULL;
    if (!word || term_count == TERMS) usage();

    unsigned long n;
    if (strcmp(word, "port") == 0) {
        if (!number(value, 65535, &n)) usage();
        t.what  = PORT;
        t.value = n;
        used += 2;
    } else if (strcmp(word, "host") == 0) {
        if (!value) usage();
        t.what = HOST;
        t.addresses = net_lookup(value, t.address, ADDRESSES, NULL);
        if (t.addresses < 0) {
            fprintf(stderr, "sniffer: %s: %s\n", value, net_message(t.addresses));
            exit(1);
        }
        used += 2;
    } else {
        unsigned i = 0;
        while (i < sizeof words / sizeof words[0] && strcmp(word, words[i].name) != 0) i++;
        if (i == sizeof words / sizeof words[0]) {
            fprintf(stderr, _("sniffer: unknown word \"%s\" in the filter\n"), word);
            usage();
        }
        t.what  = words[i].what;
        t.value = words[i].value;
        t.other = words[i].other;
        used++;
    }
    terms[term_count++] = t;
    return used;
}

static int is_true(const struct term *t, const struct packet *p)
{
    switch (t->what) {
        case TYPE:     return p->type == t->value;
        case PROTOCOL: return p->protocol == t->value
                              || (t->other != ANY && p->protocol == t->other);
        case PORT:     return p->from_port == t->value || p->to_port == t->value
                              || (t->other != ANY && (p->from_port == t->other
                                                      || p->to_port == t->other));
        case HOST:
            for (int i = 0; p->address == 4 && i < t->addresses; i++)
                if (memcmp(t->address[i], p->from, 4) == 0
                    || memcmp(t->address[i], p->to, 4) == 0) return 1;
    }
    return 0;
}

static int wanted(const struct packet *p)
{
    for (int i = 0; i < term_count; i++)
        if (is_true(&terms[i], p) == terms[i].not) return 0;
    return 1;
}

// ---- Files ----

struct file_header {
    uint32_t magic;                 // 0xA1B2C3D4 = microseconds
    uint16_t major, minor;          // 2.4
    uint32_t zone, accuracy;        // always 0
    uint32_t size;                  // largest packet
    uint32_t type;                  // 1 = Ethernet
};
struct file_packet {
    uint32_t seconds, micros;       // UTC since 1970
    uint32_t size, length;          // here and on the cable
};

static void write_error(void)
{
    fprintf(stderr, _("sniffer: %s: write error, disk full?\n"), out_name);
    exit(1);
}

static void create_file(void)
{
    struct file_header h = { 0xA1B2C3D4, 2, 4, 0, 0, PACKET_MAX - 1, 1 };
    out = fopen(out_name, "wb");
    if (!out) {
        fprintf(stderr, _("sniffer: cannot create %s\n"), out_name);
        exit(1);
    }
    if (fwrite(&h, sizeof h, 1, out) != 1) write_error();
}

static void write_packet(const struct packet *p, uint64_t time)
{
    struct file_packet h = { timezone_to_utc(time / 1000000), time % 1000000,
                             p->size, p->length };
    if (fwrite(&h, sizeof h, 1, out) != 1
        || fwrite(p->data, 1, p->size, out) != p->size) write_error();
}

// ---- Screen ----

static void show_hex(const struct packet *p)
{
    for (unsigned at = 0; at < p->size; at += 16) {
        printf("  %04x ", at);
        for (unsigned i = at; i < at + 16; i++) {
            if (i < p->size) printf(" %02x", p->data[i]);
            else             printf("   ");
        }
        printf("  ");
        for (unsigned i = at; i < at + 16 && i < p->size; i++)
            putchar(p->data[i] >= ' ' && p->data[i] < 0x7F ? p->data[i] : '.');
        putchar('\n');
    }
}

// On the screen a long line goes on below the text, not below the time. A file or
// another program gets it in one piece
static void show_line(const char *line)
{
    unsigned width = 79;
    if (isatty(1)) {
        while (strlen(line) > width) {
            unsigned n = width;
            while (n > width / 2 && line[n] != ' ') n--;
            if (line[n] != ' ') n = width;
            printf("%.*s\n%13s", (int)n, line, "");
            line += n;
            while (*line == ' ') line++;
            width = 79 - 13;
        }
    }
    puts(line);
}

// time = local time in microseconds since 1970. Returns 0 if it was the last one
static int take(struct packet *p, uint64_t time)
{
    decode(p);
    if (!wanted(p)) return 1;
    if (out) write_packet(p, time);
    if (!quiet) {
        unsigned second = time / 1000000 % 86400;
        char line[sizeof p->text + 16];
        snprintf(line, sizeof line, "%02u:%02u:%02u.%03u %s", second / 3600,
                 second / 60 % 60, second % 60, (unsigned)(time % 1000000 / 1000),
                 p->text);
        show_line(line);
        if (hex) show_hex(p);
    }
    return ++shown != limit;
}

// ---- Packets from a file ----

static uint32_t swap(uint32_t n, int other)
{
    return other ? __builtin_bswap32(n) : n;
}

static int show_file(const char *name)
{
    struct file_header h;
    struct file_packet f;
    FILE *in = fopen(name, "rb");
    if (!in) {
        fprintf(stderr, _("sniffer: cannot open %s\n"), name);
        return 1;
    }
    int ok = fread(&h, sizeof h, 1, in) == 1;
    // The byte order is that of the computer which has written it
    int other = h.magic == 0xD4C3B2A1 || h.magic == 0x4D3CB2A1;
    uint32_t magic = swap(h.magic, other);
    int nano = magic == 0xA1B23C4D;
    if (!ok || (magic != 0xA1B2C3D4 && !nano)
        || (swap(h.type, other) & 0xFFFFFFF) != 1) {
        fprintf(stderr, _("sniffer: %s is not a pcap file with Ethernet packets\n"), name);
        fclose(in);
        return 1;
    }
    size_t n;
    int result = 0;
    while ((n = fread(&f, 1, sizeof f, in)) > 0) {
        struct packet p = { .data = data, .size = swap(f.size, other),
                            .length = swap(f.length, other) };
        if (n != sizeof f || p.size > PACKET_MAX
            || fread(data, 1, p.size, in) != p.size) {
            fprintf(stderr, _("sniffer: %s is damaged or incomplete\n"), name);
            result = 1;
            break;
        }
        if (p.length < p.size) p.length = p.size;
        uint32_t micros = swap(f.micros, other) / (nano ? 1000 : 1);
        uint64_t time = timezone_to_local(swap(f.seconds, other));
        if (!take(&p, time * 1000000 + micros % 1000000) || key_break()) break;
    }
    fclose(in);
    return result;
}

// ---- Packets from the network ----

static uint64_t clock_offset;       // from the time of the kernel to that of the clock
static unsigned lost;

static int next(struct packet *p, uint64_t *time, unsigned timeout)
{
    struct net_capture c = { .size = sizeof data, .timeout = timeout, .data = data };
    int64_t r = (int64_t)bdos_call(0x11C, (uint64_t)&c);
    lost = c.lost;
    if (r != 0) return 0;
    p->data   = data;
    p->size   = c.size;
    p->length = c.length;
    *time = c.time + clock_offset;
    return 1;
}

static void start(unsigned keep)
{
    int64_t r = (int64_t)bdos_call(0x11B, keep);
    if (r != 0) {
        fprintf(stderr, r == ERR_ACCESS
                ? _("sniffer: another sniffer is already running\n")
                : _("sniffer: no network adapter found\n"));
        exit(1);
    }
    // What time is it, compared with the time of the kernel?
    struct timespec now;
    struct net_capture c = { .size = 0, .data = data };
    bdos_call(0x11C, (uint64_t)&c);
    timespec_get(&now, TIME_UTC);
    clock_offset = now.tv_sec * 1000000ull + now.tv_nsec / 1000 - c.now;
}

static int stopped(void)
{
    if (key_break()) return 1;
    if (!isatty(0) || !key_ready()) return 0;
    int c = key_read() & 0xFF;
    return c == 'q' || c == 'Q' || c == 0x1B;
}

static void live(void)
{
    struct packet p;
    uint64_t time;
    if (isatty(0)) fprintf(stderr, _("Waiting for packets, q ends the program\n"));
    for (int n = 0; !stopped(); ) {
        if (next(&p, &time, n ? 0 : 50)) {
            if (!take(&p, time)) return;
            n = 1;
        } else {
            fflush(stdout);
            n = 0;
        }
    }
}

static void during(const char *command)
{
    struct packet p;
    uint64_t time;
    fflush(stdout);
    key_break();                    // Ctrl-C ends the command, but not us
    if (system(command) == -1)
        fprintf(stderr, _("sniffer: cannot start COMMAND.COM\n"));
    uint64_t begin = net_micros();  // the last packets of a connection
    while (net_micros() - begin < 200000) bdos_call(0x0B, 0);
    key_break();
    bdos_call(0x11B, 0);
    while (next(&p, &time, 0) && take(&p, time) && !stopped())
        ;
}

int main(int argc, char **argv)
{
    const char *in_name = NULL;
    char command[240] = "";         // spawnl() can pass on 255 with the rest
    unsigned long keep = NET_FRAME;
    int run = 0;

    for (int i = 1; i < argc && !run; ) {
        const char *a = argv[i], *value = argv[i + 1];
        if (a[0] != '-') {
            i += read_term(argv + i);
        } else if (strcmp(a, "-x") == 0) {
            hex = 1;
            i++;
        } else if (strcmp(a, "-q") == 0) {
            quiet = 1;
            i++;
        } else if (strcmp(a, "-run") == 0) {
            run = 1;
            for (i++; i < argc; i++) {
                const char *quote = strchr(argv[i], ' ') || !*argv[i] ? "\"" : "";
                size_t used = strlen(command);
                if ((size_t)snprintf(command + used, sizeof command - used, "%s%s%s%s",
                                     used ? " " : "", quote, argv[i], quote)
                    >= sizeof command - used) usage();
            }
            if (!*command) usage();
        } else {
            if (!value) usage();
            if      (strcmp(a, "-w") == 0) out_name = value;
            else if (strcmp(a, "-r") == 0) in_name = value;
            else if (strcmp(a, "-n") == 0) { if (!number(value, 999999999, &limit)) usage(); }
            else if (strcmp(a, "-s") == 0) { if (!number(value, PACKET_MAX, &keep)) usage(); }
            else usage();
            i += 2;
        }
    }
    if (in_name && (run || (out_name && stricmp(in_name, out_name) == 0))) usage();
    if (quiet && !out_name) usage();

    timezone_read("sniffer");
    int result = 0;
    if (in_name) {
        if (out_name) create_file();
        result = show_file(in_name);
    } else {
        start(keep);
        if (out_name) create_file();
        if (run) during(command);
        else     live();
    }
    fflush(stdout);
    if (out && fclose(out) != 0) write_error();
    if (out) fprintf(stderr, _("Packets written to %s: %lu\n"), out_name, shown);
    else if (result == 0 || shown) fprintf(stderr, _("Packets: %lu\n"), shown);
    if (lost) fprintf(stderr, _("Lost because the memory was full: %u\n"), lost);
    return result;
}
