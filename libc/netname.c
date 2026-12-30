// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// netname.c: find the addresses that belong to names
//
// Like the resolver of Linux: first the file hosts, then a DNS server (RFC 1035)

#include <ctype.h>
#include <libintl.h>
#include <netname.h>
#include <nls.h>
#include <stdio.h>
#include <string.h>
#include "bdos.h"

#define DNS_PORT    53
#define DNS_SIZE    512             // longest message by UDP
#define DNS_HEADER  12
#define SERVERS     3               // as in Linux
#define SEARCHES    6
#define NAME_SIZE   256
#define TYPE_A      1               // IPv4 address
#define CLASS_IN    1

// ---- Small things ----

uint64_t net_micros(void)
{
    uint64_t t, frequency;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(t));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return t / frequency * 1000000 + t % frequency * 1000000 / frequency;
}

// The counter runs with 54 MHz, and nobody else knows exactly when we read it
uint64_t net_random(void)
{
    static uint64_t state;
    uint64_t t;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(t));
    state = (state ^ t) + 0x9E3779B97F4A7C15;
    uint64_t r = state;
    r = (r ^ r >> 30) * 0xBF58476D1CE4E5B9;
    r = (r ^ r >> 27) * 0x94D049BB133111EB;
    return r ^ r >> 31;
}

int net_parse_ip(const char *s, uint8_t *ip)
{
    unsigned part[4];
    char rest;
    if (!isdigit((unsigned char)*s)
        || sscanf(s, "%3u.%3u.%3u.%3u%c", &part[0], &part[1], &part[2], &part[3],
                  &rest) != 4) return 0;
    for (int i = 0; i < 4; i++) {
        if (part[i] > 255) return 0;
        ip[i] = part[i];
    }
    return 1;
}

char *net_format_ip(char *buf, const uint8_t *ip)
{
    snprintf(buf, 16, "%u.%u.%u.%u", ip[0], ip[1], ip[2], ip[3]);
    return buf;
}

const char *net_message(int error)
{
    switch (error) {
        case ERR_NETWORK:   return _("no connection, see ipconfig");
        case ERR_NO_ANSWER: return _("the DNS server does not answer");
        case ERR_NOT_FOUND: return _("there is no such name");
        case ERR_INVALID:   return _("not a valid name or address");
        case NET_NO_SERVER: return _("no DNS server known, see ipconfig");
        case NET_FAILED:    return _("the DNS server reports an error");
        default:            return _("network error");
    }
}

// ---- Configuration ----

int net_config_line(FILE *f, char *line, int size, char **words)
{
    while (fgets(line, size, f)) {
        line[strcspn(line, "#;")] = 0;
        int n = 0;
        for (char *w = strtok(line, " \t\r\n"); w && n < NET_WORDS;
             w = strtok(0, " \t\r\n")) words[n++] = w;
        if (n) return n;
    }
    return 0;
}

static struct {
    int     servers, searches;
    uint8_t server[SERVERS][4];
    char    search[SEARCHES][NAME_SIZE];
} config;

static void read_config(void)
{
    static int done;
    if (done) return;
    done = 1;

    char line[1024], *words[NET_WORDS];
    int n;
    FILE *f = fopen(NET_CONFIG "resolv.conf", "r");
    while (f && (n = net_config_line(f, line, sizeof line, words)) > 0) {
        if (strcmp(words[0], "nameserver") == 0 && n > 1) {
            // Addresses for IPv6 can be there, too, we cannot use them
            if (config.servers < SERVERS
                && net_parse_ip(words[1], config.server[config.servers]))
                config.servers++;
        } else if (strcmp(words[0], "search") == 0
                   || strcmp(words[0], "domain") == 0) {
            config.searches = 0;            // the last line counts
            for (int i = 1; i < n && config.searches < SEARCHES; i++)
                snprintf(config.search[config.searches++], NAME_SIZE, "%s",
                         words[i]);
        }
    }
    if (f) fclose(f);

    struct net_info info;
    static const uint8_t none[4];
    if (config.servers == 0
        && (int64_t)bdos_call2(0x10A, 0, (uint64_t)&info) == 0
        && memcmp(info.dns, none, 4) != 0)
        memcpy(config.server[config.servers++], info.dns, 4);
}

int net_dns_servers(uint8_t (*ip)[4], int max)
{
    read_config();
    int n = config.servers < max ? config.servers : max;
    memcpy(ip, config.server, n * 4);
    return n;
}

static int look_in_hosts(const char *name, uint8_t (*ip)[4], int max)
{
    char line[1024], *words[NET_WORDS];
    int n, count = 0;
    FILE *f = fopen(NET_CONFIG "hosts", "r");
    if (!f) return 0;
    while (count < max && (n = net_config_line(f, line, sizeof line, words)) > 0)
        for (int i = 1; i < n; i++)
            if (stricmp(words[i], name) == 0) {
                count += net_parse_ip(words[0], ip[count]);
                break;
            }
    fclose(f);
    return count;
}

// ---- DNS ----

static unsigned get16(const uint8_t *p)
{
    return p[0] << 8 | p[1];
}

static void put16(uint8_t *p, unsigned value)
{
    p[0] = value >> 8;
    p[1] = value;
}

// Write the question, returns its size, 0 = not a valid name. In a message every
// part of a name has its length in front, 0 is the end
static int build_question(uint8_t *message, const char *name)
{
    memset(message, 0, DNS_HEADER);
    put16(message, net_random());
    message[2] = 1;                     // please ask other servers, too
    message[5] = 1;                     // one question
    int size = DNS_HEADER;
    if (strlen(name) > 253) return 0;
    while (*name) {
        int length = strcspn(name, ".");
        if (length < 1 || length > 63) return 0;
        message[size++] = length;
        memcpy(&message[size], name, length);
        size += length;
        name += length;
        if (*name == '.') name++;
    }
    if (size == DNS_HEADER) return 0;
    message[size++] = 0;
    put16(&message[size], TYPE_A);
    put16(&message[size + 2], CLASS_IN);
    return size + 4;
}

// Position behind the name at pos, 0 = damaged
static int skip_name(const uint8_t *message, int size, int pos)
{
    while (pos < size) {
        int length = message[pos];
        if (length == 0) return pos + 1;
        if (length >= 0xC0) return pos + 2;     // goes on elsewhere
        pos += 1 + length;
    }
    return 0;
}

// Is it the answer to our question? The server repeats the question
static int is_answer(const uint8_t *answer, int size, const uint8_t *question,
                     int question_size)
{
    if (size < question_size || !(answer[2] & 0x80)
        || get16(answer) != get16(question) || get16(&answer[4]) != 1) return 0;
    for (int i = DNS_HEADER; i < question_size; i++)
        if (tolower(answer[i]) != tolower(question[i])) return 0;
    return 1;
}

// Collect the addresses. If the name is only another name for something else, the
// server also sends the addresses of that
static int read_answer(const uint8_t *answer, int size, int pos,
                       uint8_t (*ip)[4], int max)
{
    int code = answer[3] & 0xF, count = 0;
    int complete = !(answer[2] & 2);    // otherwise it was too long for UDP
    if (code == 3) return ERR_NOT_FOUND;
    if (code != 0) return NET_FAILED;
    for (int left = get16(&answer[6]); left > 0 && count < max; left--) {
        pos = skip_name(answer, size, pos);
        int length = pos && pos + 10 <= size ? (int)get16(&answer[pos + 8]) : size;
        if (pos + 10 + length > size) {
            complete = 0;
            break;
        }
        if (get16(&answer[pos]) == TYPE_A && get16(&answer[pos + 2]) == CLASS_IN
            && length == 4) memcpy(ip[count++], &answer[pos + 10], 4);
        pos += 10 + length;
    }
    return count ? count : complete ? ERR_NOT_FOUND : NET_FAILED;
}

static int ask(int socket, const uint8_t *server, const char *name,
               unsigned timeout, uint8_t (*ip)[4], int max)
{
    uint8_t question[DNS_SIZE], answer[DNS_SIZE];
    int size = build_question(question, name);
    if (size == 0) return ERR_INVALID;

    struct udp_packet p = { .socket = socket, .port = DNS_PORT, .size = size,
                            .data = question };
    memcpy(p.ip, server, 4);
    int r = (int)bdos_call(0x10F, (uint64_t)&p);
    if (r != 0) return r;

    uint64_t start = net_micros();
    for (;;) {
        unsigned passed = (net_micros() - start) / 1000;
        if (passed >= timeout) return ERR_NO_ANSWER;
        p.data = answer;
        p.size = sizeof answer;
        p.timeout = timeout - passed;
        r = (int)bdos_call(0x110, (uint64_t)&p);
        if (r != 0) return r;
        if (memcmp(p.ip, server, 4) == 0 && p.port == DNS_PORT
            && is_answer(answer, p.size, question, size))
            return read_answer(answer, p.size, size, ip, max);
    }
}

static int ask_all(int socket, const char *name, uint8_t (*ip)[4], int max,
                   const uint8_t *server)
{
    int count = server ? 1 : config.servers, result = ERR_NO_ANSWER;
    if (count == 0) return NET_NO_SERVER;
    for (unsigned timeout = 2000; timeout <= 4000; timeout += 2000)
        for (int i = 0; i < count; i++) {
            int r = ask(socket, server ? server : config.server[i], name,
                        timeout, ip, max);
            if (r != ERR_NO_ANSWER && r != NET_FAILED) return r;
            if (r == NET_FAILED) result = r;
        }
    return result;
}

int net_lookup(const char *name, uint8_t (*ip)[4], int max, const uint8_t *server)
{
    if (max < 1) return ERR_INVALID;
    if (name[strspn(name, "0123456789.")] == 0)
        return net_parse_ip(name, ip[0]) ? 1 : ERR_INVALID;

    int r = server ? 0 : look_in_hosts(name, ip, max);
    if (r > 0) return r;
    read_config();
    int socket = (int)bdos_call(0x10E, 0);
    if (socket < 0) return socket;

    // Names with a dot are probably complete, others need an ending first. A dot
    // at the end forbids to add one
    size_t length = strlen(name);
    int dot = strchr(name, '.') != 0;
    int endings = name[length - 1] == '.' ? 0 : config.searches;
    int failed = 0;
    r = ERR_NOT_FOUND;
    for (int i = 0; i <= endings; i++) {
        char full[2 * NAME_SIZE];
        int ending = dot ? i - 1 : i;           // -1 or behind the last = none
        if (ending >= 0 && ending < endings)
            snprintf(full, sizeof full, "%s.%s", name, config.search[ending]);
        else
            snprintf(full, sizeof full, "%s", name);
        r = ask_all(socket, full, ip, max, server);
        if (r == NET_FAILED) failed = 1;
        else if (r != ERR_NOT_FOUND) break;
    }
    bdos_call(0x111, socket);
    return r == ERR_NOT_FOUND && failed ? NET_FAILED : r;
}
