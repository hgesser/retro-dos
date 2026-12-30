// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// decode.c: what is in a packet? Formats from the RFCs 791 (IPv4), 826 (ARP), 792
// and 4443 (ICMP), 768 (UDP), 9293 (TCP), 8200 (IPv6), 1035 (DNS), 2131 (DHCP)

#include <netname.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "decode.h"

// A part of the packet. Only the functions below read from it, they give 0 for
// everything behind its end
struct part {
    const uint8_t *data;
    unsigned size;              // bytes that we have
    unsigned length;            // bytes that there were
};

static unsigned get8(const struct part *p, unsigned at)
{
    return at < p->size ? p->data[at] : 0;
}

static unsigned get16(const struct part *p, unsigned at)
{
    return get8(p, at) << 8 | get8(p, at + 1);
}

static uint32_t get32(const struct part *p, unsigned at)
{
    return (uint32_t)get16(p, at) << 16 | get16(p, at + 2);
}

static void get_bytes(const struct part *p, unsigned at, uint8_t *to, unsigned n)
{
    for (unsigned i = 0; i < n; i++) to[i] = get8(p, at + i);
}

static struct part skip(struct part p, unsigned n)
{
    if (n > p.length) n = p.length;
    p.length -= n;
    if (n > p.size) n = p.size;
    p.data += n;
    p.size -= n;
    return p;
}

static void shorten(struct part *p, unsigned length)
{
    if (p->length > length) p->length = length;
    if (p->size > length)   p->size = length;
}

// ---- Text ----

static void add(struct packet *p, const char *format, ...)
    __attribute__((format(printf, 2, 3)));
static void add(struct packet *p, const char *format, ...)
{
    size_t used = strlen(p->text);
    va_list list;
    va_start(list, format);
    vsnprintf(p->text + used, sizeof p->text - used, format, list);
    va_end(list);
}

// Characters from the network could be commands for the terminal
static void add_char(struct packet *p, unsigned c)
{
    add(p, "%c", c > ' ' && c < 0x7F ? c : '.');
}

static void add_mac(struct packet *p, const struct part *from, unsigned at)
{
    for (int i = 0; i < 6; i++)
        add(p, "%s%02x", i ? ":" : "", get8(from, at + i));
}

// IPv6: the longest row of zeros becomes "::"
static void add_address(struct packet *p, const uint8_t *a, unsigned size)
{
    if (size == 4) {
        char text[16];
        add(p, "%s", net_format_ip(text, a));
        return;
    }
    unsigned word[8], best = 8, best_length = 1;
    for (int i = 0; i < 8; i++) word[i] = a[2 * i] << 8 | a[2 * i + 1];
    for (unsigned i = 0; i < 8; i++) {
        unsigned n = 0;
        while (i + n < 8 && word[i + n] == 0) n++;
        if (n > best_length) {
            best = i;
            best_length = n;
        }
    }
    for (unsigned i = 0; i < 8; i++) {
        if (i == best) {
            add(p, "::");
            i += best_length - 1;
        } else {
            add(p, "%s%x", i && i != best + best_length ? ":" : "", word[i]);
        }
    }
}

static void add_end(struct packet *p, const uint8_t *address, int port)
{
    int brackets = port != ANY && p->address == 16;
    if (brackets) add(p, "[");
    add_address(p, address, p->address);
    if (brackets) add(p, "]");
    if (port != ANY) add(p, ":%d", port);
}

static void add_ends(struct packet *p, const char *protocol)
{
    add(p, "%-4s ", protocol);
    add_end(p, p->from, p->from_port);
    add(p, " > ");
    add_end(p, p->to, p->to_port);
}

static int has_port(const struct packet *p, int port)
{
    return p->from_port == port || p->to_port == port;
}

// ---- DNS ----

// Returns the position behind the name. A name can go on somewhere else before it
static unsigned dns_name(struct packet *p, const struct part *d, unsigned at, int show)
{
    unsigned end = 0, first = 1;
    for (int jumps = 0; jumps < 16; ) {
        unsigned n = get8(d, at);
        if (n >= 0xC0) {
            if (!end) end = at + 2;
            at = (n & 0x3F) << 8 | get8(d, at + 1);
            jumps++;
            continue;
        }
        at++;
        if (n == 0 || n >= 0x40 || at >= d->size) break;
        if (show && !first) add(p, ".");
        first = 0;
        for (unsigned i = 0; i < n; i++) if (show) add_char(p, get8(d, at + i));
        at += n;
    }
    if (show && first) add(p, ".");
    return end ? end : at;
}

static void dns_type(struct packet *p, unsigned type)
{
    static const struct { unsigned type; const char *name; } names[] = {
        { 1, "A" }, { 2, "NS" }, { 5, "CNAME" }, { 6, "SOA" }, { 12, "PTR" },
        { 15, "MX" }, { 16, "TXT" }, { 28, "AAAA" }, { 33, "SRV" }, { 65, "HTTPS" },
    };
    for (unsigned i = 0; i < sizeof names / sizeof names[0]; i++) {
        if (names[i].type != type) continue;
        add(p, "%s", names[i].name);
        return;
    }
    add(p, "type %u", type);
}

static void dns(struct packet *p, const struct part *d)
{
    if (d->size < 12) return;
    unsigned flags = get16(d, 2), questions = get16(d, 4), answers = get16(d, 6);
    unsigned at = 12;
    add(p, " DNS");
    for (unsigned i = 0; i < questions && at < d->size; i++) {
        if (i < 4) add(p, " ");
        at = dns_name(p, d, at, i < 4);
        if (i < 4) {
            add(p, " ");
            dns_type(p, get16(d, at));
        }
        at += 4;
    }
    if (!(flags & 0x8000)) {
        add(p, "?");
        return;
    }
    if ((flags & 15) == 3)      add(p, ": no such name");
    else if (flags & 15)        add(p, ": error %u", flags & 15);
    else if (!answers)          add(p, ": nothing found");
    else                        add(p, " =");
    for (unsigned i = 0; i < answers && i < 8 && at < d->size; i++) {
        if (i) add(p, ",");
        if (!questions) {               // answers without a question tell what they
            add(p, " ");                // are about
            at = dns_name(p, d, at, 1);
        } else {
            at = dns_name(p, d, at, 0);
        }
        unsigned type = get16(d, at), size = get16(d, at + 8);
        at += 10;
        add(p, " ");
        uint8_t ip[16];
        if ((type == 1 && size == 4) || (type == 28 && size == 16)) {
            get_bytes(d, at, ip, size);
            add_address(p, ip, size);
        } else if (type == 2 || type == 5 || type == 12) {
            dns_name(p, d, at, 1);
        } else {
            dns_type(p, type);
        }
        at += size;
    }
}

// ---- DHCP ----

static void dhcp(struct packet *p, const struct part *d)
{
    static const char *const names[] = {
        "", "discover", "offer", "request", "decline", "ack", "nak", "release",
        "inform",
    };
    if (get32(d, 236) != 0x63825363) return;
    unsigned at = 240, kind = 0;
    while (at < d->size && get8(d, at) != 255 && !kind) {
        if (get8(d, at) == 0) {
            at++;
            continue;
        }
        if (get8(d, at) == 53) kind = get8(d, at + 2);
        at += 2 + get8(d, at + 1);
    }
    add(p, " DHCP");
    if (kind > 0 && kind < sizeof names / sizeof names[0]) add(p, " %s", names[kind]);
    if (get32(d, 16)) {
        uint8_t ip[4];
        get_bytes(d, 16, ip, 4);
        add(p, " ");
        add_address(p, ip, 4);
    }
}

// ---- Protocols on top of IP ----

static void udp(struct packet *p, struct part d)
{
    if (d.size < 4) {
        add_ends(p, "UDP");
        return;
    }
    p->from_port = get16(&d, 0);
    p->to_port   = get16(&d, 2);
    add_ends(p, "UDP");
    d = skip(d, 8);
    add(p, " %u", d.length);
    if (has_port(p, 53) || has_port(p, 5353))   dns(p, &d);
    else if (has_port(p, 67) || has_port(p, 68)) dhcp(p, &d);
    else if (has_port(p, 123))                  add(p, " NTP");
}

// Show what a protocol made of text begins with, otherwise the kind of TLS record
static void tcp_content(struct packet *p, const struct part *d)
{
    static const char *const text[] = {
        "GET ", "HEAD ", "POST ", "PUT ", "HTTP/", "NICK ", "USER ", "PRIVMSG ",
        "PING ", "PONG ", "JOIN ", ":",
    };
    static const char *const tls[] = { "change cipher", "alert", "handshake", "data" };
    unsigned kind = get8(d, 0);
    if (d->size >= 5 && kind >= 20 && kind <= 23 && get8(d, 1) == 3) {
        add(p, " TLS %s", tls[kind - 20]);
        return;
    }
    for (unsigned i = 0; i < sizeof text / sizeof text[0]; i++) {
        unsigned n = strlen(text[i]);
        if (d->size < n || memcmp(d->data, text[i], n) != 0) continue;
        add(p, " ");
        for (unsigned k = 0; k < d->size && k < 100; k++) {
            if (d->data[k] == '\r' || d->data[k] == '\n') break;
            if (d->data[k] == ' ') add(p, " ");
            else                   add_char(p, d->data[k]);
        }
        return;
    }
}

static void tcp(struct packet *p, struct part d)
{
    static const char *const names[] = { "FIN", "SYN", "RST", "PSH", "ACK", "URG" };
    if (d.size < 4) {
        add_ends(p, "TCP");
        return;
    }
    p->from_port = get16(&d, 0);
    p->to_port   = get16(&d, 2);
    add_ends(p, "TCP");
    if (d.size < 14) return;
    unsigned flags = get8(&d, 13), header = (get8(&d, 12) >> 4) * 4;
    for (int i = 0; i < 6; i++) if (flags & 1 << i) add(p, " %s", names[i]);
    if (header < 20) {
        add(p, " damaged");
        return;
    }
    d = skip(d, header);
    if (d.length == 0) return;
    add(p, " %u", d.length);
    tcp_content(p, &d);
}

static void icmp(struct packet *p, const struct part *d)
{
    unsigned type = get8(d, 0), code = get8(d, 1);
    int v6 = p->address == 16;
    add_ends(p, v6 ? "ICMP6" : "ICMP");
    if (d->size < 8) return;
    if (type == (v6 ? 128 : 8))      add(p, " ping %u", get16(d, 6));
    else if (type == (v6 ? 129 : 0)) add(p, " answer %u", get16(d, 6));
    else if (type == (v6 ? 1 : 3))
        add(p, code == (v6 ? 4 : 3) ? " port closed" : " cannot be reached");
    else if (type == (v6 ? 3 : 11))  add(p, " on the way too long");
    else if (!v6 && type == 5)       add(p, " better way");
    else if (v6 && (type == 133 || type == 134)) add(p, " router");
    else if (v6 && (type == 135 || type == 136)) {
        uint8_t ip[16];
        get_bytes(d, 8, ip, 16);
        add(p, type == 135 ? " who has " : " here is ");
        add_address(p, ip, 16);
    } else {
        add(p, " type %u", type);
    }
}

static void inside_ip(struct packet *p, struct part d)
{
    char number[16];
    switch (p->protocol) {
        case 1:  if (p->address == 4) { icmp(p, &d); return; }  break;
        case 58: if (p->address == 16) { icmp(p, &d); return; } break;
        case 6:  tcp(p, d); return;
        case 17: udp(p, d); return;
        case 2:  add_ends(p, "IGMP"); return;
    }
    snprintf(number, sizeof number, "IP/%d", p->protocol);
    add_ends(p, number);
    add(p, " %u", d.length);
}

static void ip4(struct packet *p, struct part d)
{
    unsigned header = (get8(&d, 0) & 15) * 4, total = get16(&d, 2);
    if (d.size < 20 || get8(&d, 0) >> 4 != 4 || header < 20) {
        add(p, "IPv4 damaged");
        return;
    }
    p->address  = 4;
    p->protocol = get8(&d, 9);
    get_bytes(&d, 12, p->from, 4);
    get_bytes(&d, 16, p->to, 4);
    unsigned offset = (get16(&d, 6) & 0x1FFF) * 8;
    // Small packets have filling behind them. 0 = the adapter writes the size later
    if (total >= header) shorten(&d, total);
    d = skip(d, header);
    if (offset) {
        add_ends(p, "IPv4");
        add(p, " %u, fragment from %u", d.length, offset);
        return;
    }
    inside_ip(p, d);
}

static void ip6(struct packet *p, struct part d)
{
    if (d.size < 40 || get8(&d, 0) >> 4 != 6) {
        add(p, "IPv6 damaged");
        return;
    }
    p->address  = 16;
    p->protocol = get8(&d, 6);
    get_bytes(&d, 8, p->from, 16);
    get_bytes(&d, 24, p->to, 16);
    unsigned length = get16(&d, 4);
    d = skip(d, 40);
    if (length) shorten(&d, length);
    // Options for all routers, or for the receiver, or the way
    while ((p->protocol == 0 || p->protocol == 60 || p->protocol == 43) && d.size >= 8) {
        p->protocol = get8(&d, 0);
        d = skip(d, 8 + get8(&d, 1) * 8);
    }
    inside_ip(p, d);
}

static void arp(struct packet *p, const struct part *d)
{
    // Only Ethernet and IPv4, there is hardly anything else
    if (d->size < 28 || get32(d, 0) != 0x00010800 || get16(d, 4) != 0x0604) {
        add(p, "ARP  damaged");
        return;
    }
    p->address = 4;
    get_bytes(d, 14, p->from, 4);
    get_bytes(d, 24, p->to, 4);
    add(p, "ARP  ");
    if (get16(d, 6) == 1) {
        add(p, "who has ");
        add_address(p, p->to, 4);
        add(p, "? asks ");
        add_address(p, p->from, 4);
    } else {
        add_address(p, p->from, 4);
        add(p, " has ");
        add_mac(p, d, 8);
    }
}

void decode(struct packet *p)
{
    struct part d = { p->data, p->size, p->length };
    p->protocol = p->from_port = p->to_port = ANY;
    p->address  = 0;
    p->text[0]  = 0;
    p->type     = get16(&d, 12);
    if (p->size < 14) {
        add(p, "damaged");
        return;
    }
    struct part inside = skip(d, 14);
    if (p->type == 0x8100) {                    // number of a virtual network
        p->type = get16(&d, 16);
        inside  = skip(d, 18);
    }
    switch (p->type) {
        case 0x0800: ip4(p, inside);  break;
        case 0x86DD: ip6(p, inside);  break;
        case 0x0806: arp(p, &inside); break;
        default:
            add(p, "%04X ", p->type);           // below 0600h it is a size
            add_mac(p, &d, 6);
            add(p, " > ");
            add_mac(p, &d, 0);
            add(p, " %u", inside.length);
    }
}
