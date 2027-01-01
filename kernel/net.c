// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// net.c: TCP/IP, connects lwIP to the network adapter and the BDOS
//
// lwIP does nothing by itself, net_poll() drives it. Nothing else may call lwIP
// at the same time, see "busy"

#include "bdos.h"
#include "bios.h"
#include "core.h"
#include "log.h"
#include "net.h"
#include "service.h"
#include "timer.h"
#include "wlan.h"

#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/etharp.h"
#include "lwip/icmp.h"
#include "lwip/inet_chksum.h"
#include "lwip/init.h"
#include "lwip/ip4.h"
#include "lwip/raw.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"
#include "lwip/udp.h"

#define ADAPTER       0             // number of the one with a cable, see bios.h
#define POLL_INTERVAL 100           // microseconds
#define POLL_PACKETS  64            // then let the program go on

// There can be a cable and a WLAN, but lwIP only knows one adapter: the one we use at the
// moment. The cable has priority
#define CABLE 0
#define WLAN  1
static struct netif adapter;
static int     medium;              // CABLE or WLAN
static int     there[2];            // do we have them?
static uint8_t macs[2][6];
static int running = 0;             // there is an adapter
static int busy = 0;                // lwIP is working

// One packet, behind the two bytes that lwIP wants in front (ETH_PAD_SIZE)
static uint8_t frame[2 + 2048] __attribute__((aligned(8)));

static void refuse_late_visitors(void);

// ---- Copies of all packets ----

#define COPIES (4u << 20)

// A ring, every packet begins at a multiple of 8. The bytes in use are first to
// first + used
static uint8_t copies[COPIES] __attribute__((aligned(8), section(".bss.network")));
static struct {
    uint32_t keep;                  // bytes of each packet, 0 = do nothing
    unsigned owner;                 // level of the program, 0 = nobody
    uint32_t first, used;
    uint32_t lost;
} capture;

struct copy {
    uint64_t time;
    uint32_t length;                // on the cable
    uint32_t size;                  // so much of it follows
};

static uint32_t copy_room(uint32_t size)
{
    return (sizeof(struct copy) + size + 7) & ~7u;
}

static void ring_write(uint32_t at, const void *from, uint32_t size)
{
    at %= COPIES;
    uint32_t part = size < COPIES - at ? size : COPIES - at;
    __builtin_memcpy(copies + at, from, part);
    __builtin_memcpy(copies, (const uint8_t *)from + part, size - part);
}

static void ring_read(uint32_t at, void *to, uint32_t size)
{
    at %= COPIES;
    uint32_t part = size < COPIES - at ? size : COPIES - at;
    __builtin_memcpy(to, copies + at, part);
    __builtin_memcpy((uint8_t *)to + part, copies, size - part);
}

static void keep_copy(const uint8_t *data, uint32_t length)
{
    if (!capture.keep) return;
    struct copy c = { micros(), length,
                      length < capture.keep ? length : capture.keep };
    if (copy_room(c.size) > COPIES - capture.used) {
        capture.lost++;
        return;
    }
    uint32_t at = capture.first + capture.used;
    ring_write(at, &c, sizeof c);
    ring_write(at + sizeof c, data, c.size);
    capture.used += copy_room(c.size);
}

int net_capture_start(uint32_t keep)
{
    if (!running) return ERR_NETWORK;
    if (capture.owner && capture.owner != exec_level()) return ERR_ACCESS;
    if (keep) {
        net_poll();                 // what is waiting there came in before
        capture.owner = exec_level();
        capture.first = capture.used = capture.lost = 0;
    }
    capture.keep = keep;
    return 0;
}

int net_capture_next(struct net_capture *packet)
{
    if (!capture.owner || capture.owner != exec_level()) return ERR_ACCESS;
    uint64_t start = micros();
    net_poll();
    while (!capture.used) {
        packet->now  = micros();
        packet->lost = capture.lost;
        if (packet->now - start >= packet->timeout * 1000ull) return ERR_NO_ANSWER;
        keep_waiting();             // also calls net_poll()
    }
    struct copy c;
    ring_read(capture.first, &c, sizeof c);
    if (packet->size > c.size) packet->size = c.size;
    ring_read(capture.first + sizeof c, packet->data, packet->size);
    capture.first = (capture.first + copy_room(c.size)) % COPIES;
    capture.used -= copy_room(c.size);
    packet->length = c.length;
    packet->time   = c.time;
    packet->now    = micros();
    packet->lost   = capture.lost;
    return 0;
}

// ---- Adapter ----

static err_t send(struct netif *netif, struct pbuf *p)
{
    (void)netif;
    uint32_t size = p->tot_len - ETH_PAD_SIZE;
    if (size > NET_FRAME) return ERR_BUF;
    static uint8_t out[NET_FRAME] __attribute__((aligned(8)));
    pbuf_copy_partial(p, out, size, ETH_PAD_SIZE);
    if ((medium == WLAN ? wlan_send(out, size)
                        : bios.net_send(ADAPTER, out, size)) != 0) return ERR_IF;
    keep_copy(out, size);
    return ERR_OK;
}

static err_t adapter_init(struct netif *netif)
{
    netif->name[0]    = 'e';
    netif->name[1]    = 'n';
    netif->hostname   = "retrodos";
    netif->output     = etharp_output;
    netif->linkoutput = send;
    netif->mtu        = 1500;
    netif->flags      = NETIF_FLAG_BROADCAST | NETIF_FLAG_ETHARP
                        | NETIF_FLAG_ETHERNET;
    return ERR_OK;
}

static void print_ip(const ip4_addr_t *ip)
{
    for (int i = 0; i < 4; i++) {
        if (i) print(".");
        print_decimal(ip4_addr_get_u32(ip) >> 8 * i & 0xFF);
    }
}

// Tell about a new address, but not in the middle of a program
static void address_changed(struct netif *netif)
{
    static uint32_t told;
    const ip4_addr_t *ip = netif_ip4_addr(netif);
    uint32_t now = ip4_addr_get_u32(ip);
    if (now == told) return;
    told = now;
    if (!now) return;
    print_later(1);
    print("Network: address ");  print_ip(ip);  print("\r\n");
    print_later(0);
}

static void start(int which, const uint8_t mac[6])
{
    there[which] = 1;
    __builtin_memcpy(macs[which], mac, 6);
    if (running) return;            // receive() changes to it when it is necessary
    medium = which;
    lwip_init();
    netif_add_noaddr(&adapter, 0, adapter_init, netif_input);
    adapter.hwaddr_len = 6;
    __builtin_memcpy(adapter.hwaddr, mac, 6);
    netif_set_status_callback(&adapter, address_changed);
    netif_set_default(&adapter);
    netif_set_up(&adapter);
    dhcp_start(&adapter);           // waits until there is a connection
    running = 1;
}

void net_init(void)
{
    static struct net_info info;
    if (bios.net_device(ADAPTER, &info) == 0 && info.mac_known) start(CABLE, info.mac);
}

void net_add_wlan(const uint8_t mac[6])
{
    start(WLAN, mac);
}

// Continue with the other one. That is another network, or at least another address, so
// all connections end
static void change_to(int other)
{
    dhcp_stop(&adapter);
    netif_set_link_down(&adapter);
    netif_set_down(&adapter);
    netif_set_addr(&adapter, IP4_ADDR_ANY4, IP4_ADDR_ANY4, IP4_ADDR_ANY4);
    medium = other;
    __builtin_memcpy(adapter.hwaddr, macs[other], 6);
    netif_set_up(&adapter);
    dhcp_start(&adapter);
    log_text(LOG_NOTICE, "network", other == WLAN ? "using the WLAN" : "using the cable");
}

// Hand over one packet to lwIP. 0 = none there
static int receive(void)
{
    uint8_t *to = frame + ETH_PAD_SIZE;
    uint32_t room = sizeof frame - ETH_PAD_SIZE;
    int size = there[CABLE] ? bios.net_receive(ADAPTER, to, room) : -1;
    if (size >= 0) {
        if (medium != CABLE) change_to(CABLE);
    } else if (wlan_up()) {
        if (medium != WLAN) change_to(WLAN);
        size = wlan_receive(to, room);
    }
    if (size < 0) {
        if (netif_is_link_up(&adapter)) netif_set_link_down(&adapter);
        return 0;
    }
    if (!netif_is_link_up(&adapter)) netif_set_link_up(&adapter);
    if (size == 0) return 0;
    keep_copy(frame + ETH_PAD_SIZE, size);

    // Without memory the packet is lost, as if it had been on the cable
    struct pbuf *p = pbuf_alloc(PBUF_RAW, size + ETH_PAD_SIZE, PBUF_POOL);
    if (!p) return 1;
    pbuf_take(p, frame, size + ETH_PAD_SIZE);
    if (adapter.input(p, &adapter) != ERR_OK) pbuf_free(p);
    return 1;
}

void net_poll(void)
{
    static uint64_t last;
    if (!running || busy || micros() - last < POLL_INTERVAL) return;
    busy = 1;
    if (there[WLAN]) wlan_poll();
    for (int i = 0; i < POLL_PACKETS && receive(); i++)
        ;
    if (medium != WLAN)             // the same ones usually come by cable, too
        while (wlan_receive(frame, sizeof frame) > 0)
            ;
    sys_check_timeouts();
    netif_poll_all();               // packets to ourselves
    refuse_late_visitors();
    busy = 0;
    last = micros();
}

// ---- Information ----

static void copy_ip(uint8_t *to, const ip4_addr_t *ip)
{
    __builtin_memcpy(to, ip, 4);    // lwIP keeps them in the order of the network
}

int net_device(uint32_t n, struct net_info *info)
{
    int cable = bios.net_device(ADAPTER, info) == 0;    // fills in info
    uint32_t wlan_number = cable && medium == CABLE;
    if (n == wlan_number) {
        if (wlan_info(info) != 0) return -1;
        __builtin_memcpy(info->mac, macs[WLAN], 6);
        info->mac_known = 1;
    } else if (!cable || n > 1) {
        return -1;
    }
    if (!running || n != 0) return 0;
    copy_ip(info->ip,      netif_ip4_addr(&adapter));
    copy_ip(info->mask,    netif_ip4_netmask(&adapter));
    copy_ip(info->gateway, netif_ip4_gw(&adapter));
    if (!info->dns[0])                  // otherwise the adapter knows better, see
        copy_ip(info->dns, ip_2_ip4(dns_getserver(0)));     // qemunet.c
    return 0;
}

static int have_address(void)
{
    return running && netif_is_link_up(&adapter)
           && !ip4_addr_isany(netif_ip4_addr(&adapter));
}

// ---- ARP ----

int net_arp_entry(uint32_t n, struct arp_entry *entry)
{
    if (!running) return ERR_NETWORK;
    for (size_t i = 0; i < ARP_TABLE_SIZE; i++) {
        ip4_addr_t *ip;
        struct netif *netif;
        struct eth_addr *mac;
        if (!etharp_get_entry(i, &ip, &netif, &mac) || n-- > 0) continue;
        copy_ip(entry->ip, ip);
        __builtin_memcpy(entry->mac, mac->addr, 6);
        return 0;
    }
    return ERR_NOT_FOUND;
}

int net_arp(struct arp_entry *entry)
{
    ip4_addr_t ip;
    const ip4_addr_t *found;
    struct eth_addr *mac;

    net_poll();
    if (!have_address()) return ERR_NETWORK;
    __builtin_memcpy(&ip, entry->ip, 4);
    if (ip4_addr_eq(&ip, netif_ip4_addr(&adapter))) {
        __builtin_memcpy(entry->mac, adapter.hwaddr, 6);
        return 0;
    }
    for (int i = 0; i < 3; i++) {
        uint64_t start = micros();
        if (etharp_find_addr(&adapter, &ip, &mac, &found) < 0)
            etharp_request(&adapter, &ip);
        do {
            if (etharp_find_addr(&adapter, &ip, &mac, &found) >= 0) {
                __builtin_memcpy(entry->mac, mac->addr, 6);
                return 0;
            }
            keep_waiting();             // also calls net_poll()
        } while (micros() - start < 1000000);
    }
    return ERR_NO_ANSWER;
}

// ---- Ping ----

#define PING_ID 0x5244              // tells our answers from others

static struct raw_pcb *ping_pcb;
static struct {
    int      waiting;
    unsigned owner;             // level of the program that waits
    uint16_t sequence;
    uint64_t arrived;
    uint32_t size;
    uint8_t  ttl;
} answer;

// lwIP calls this for every ICMP packet, returns 1 = was for us. Questions from
// others are answered by lwIP itself
static u8_t ping_received(void *arg, struct raw_pcb *pcb, struct pbuf *p,
                          const ip_addr_t *from)
{
    (void)arg;
    (void)pcb;
    (void)from;
    struct ip_hdr ip;
    struct icmp_echo_hdr icmp;
    if (pbuf_copy_partial(p, &ip, sizeof ip, 0) != sizeof ip) return 0;
    uint32_t start = IPH_HL_BYTES(&ip);
    if (pbuf_copy_partial(p, &icmp, sizeof icmp, start) != sizeof icmp
        || ICMPH_TYPE(&icmp) != ICMP_ER || !answer.waiting
        || icmp.id != lwip_htons(PING_ID)
        || icmp.seqno != lwip_htons(answer.sequence)) return 0;
    answer.arrived = micros();
    answer.size    = p->tot_len - start - sizeof icmp;
    answer.ttl     = IPH_TTL(&ip);
    answer.waiting = 0;
    pbuf_free(p);
    return 1;
}

int net_ping(struct ping *ping)
{
    net_poll();
    if (!running || ping->size > PING_MAX) return running ? ERR_INVALID
                                                          : ERR_NETWORK;
    if (!ping_pcb) {
        ping_pcb = raw_new(IP_PROTO_ICMP);
        if (!ping_pcb) return ERR_MEMORY;
        raw_recv(ping_pcb, ping_received, 0);
        raw_bind(ping_pcb, IP_ADDR_ANY);
    }

    while (answer.waiting && answer.owner != exec_level()) keep_waiting();
    ip_addr_t to;
    ip_addr_set_zero_ip4(&to);
    __builtin_memcpy(ip_2_ip4(&to), ping->ip, 4);
    if (!ip4_addr_isloopback(ip_2_ip4(&to)) && !have_address())
        return ERR_NETWORK;

    uint32_t size = sizeof(struct icmp_echo_hdr) + ping->size;
    struct pbuf *p = pbuf_alloc(PBUF_IP, size, PBUF_RAM);
    if (!p) return ERR_MEMORY;
    struct icmp_echo_hdr *icmp = p->payload;
    ICMPH_TYPE_SET(icmp, ICMP_ECHO);
    ICMPH_CODE_SET(icmp, 0);
    icmp->chksum = 0;
    icmp->id     = lwip_htons(PING_ID);
    icmp->seqno  = lwip_htons(++answer.sequence);
    for (uint32_t i = 0; i < ping->size; i++)
        ((uint8_t *)(icmp + 1))[i] = 'a' + i % 26;
    icmp->chksum = inet_chksum(icmp, size);

    answer.waiting = 1;
    answer.owner   = exec_level();
    uint64_t start = micros();
    err_t error = raw_sendto(ping_pcb, p, &to);
    pbuf_free(p);
    if (error != ERR_OK) return ERR_NETWORK;

    while (answer.waiting) {
        if (micros() - start > (uint64_t)ping->timeout * 1000) {
            answer.waiting = 0;
            return ERR_NO_ANSWER;
        }
        keep_waiting();                 // also calls net_poll()
    }
    ping->time     = answer.arrived - start;
    ping->received = answer.size;
    ping->ttl      = answer.ttl;
    return 0;
}

// ---- UDP ----

#define SOCKETS     8
#define QUEUE       16              // packets waiting at one socket
// Buffers that may be waiting at all sockets together. The others must stay free,
// otherwise we could not receive anything else, see PBUF_POOL_SIZE
#define WAITING_MAX 24

static struct socket {
    struct udp_pcb *pcb;            // 0 = this one is free
    unsigned owner;                 // level of the program
    unsigned count;
    struct {
        struct pbuf *p;
        ip4_addr_t   ip;
        uint16_t     port;
    } queue[QUEUE];                 // the oldest one is at the front
} sockets[SOCKETS];

static unsigned waiting;            // buffers

// lwIP calls this for every packet to one of our ports
static void udp_received(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                         const ip_addr_t *from, u16_t port)
{
    (void)pcb;
    struct socket *s = arg;
    unsigned buffers = pbuf_clen(p);
    if (s->count == QUEUE || waiting + buffers > WAITING_MAX) {
        pbuf_free(p);
        return;
    }
    waiting += buffers;
    s->queue[s->count].p    = p;
    s->queue[s->count].ip   = *ip_2_ip4(from);
    s->queue[s->count].port = port;
    s->count++;
}

static void drop_first(struct socket *s)
{
    waiting -= pbuf_clen(s->queue[0].p);
    pbuf_free(s->queue[0].p);
    s->count--;
    for (unsigned i = 0; i < s->count; i++) s->queue[i] = s->queue[i + 1];
}

static void close_socket(struct socket *s)
{
    udp_remove(s->pcb);
    while (s->count) drop_first(s);
    s->pcb = 0;
}

// Programs can only use their own ones
static struct socket *find_socket(int n)
{
    if (n < 0 || n >= SOCKETS || !sockets[n].pcb
        || sockets[n].owner != exec_level()) return 0;
    return &sockets[n];
}

int net_udp_open(uint32_t port)
{
    if (!running) return ERR_NETWORK;
    if (port > 0xFFFF) return ERR_INVALID;
    int n = 0;
    while (n < SOCKETS && sockets[n].pcb) n++;
    if (n == SOCKETS) return ERR_TOO_MANY;
    struct socket *s = &sockets[n];
    struct udp_pcb *pcb = udp_new();
    if (!pcb) return ERR_MEMORY;

    // Nobody should be able to guess the port, that makes wrong answers harder.
    // The numbers from C000h on are free for this
    err_t error;
    int tries = 0;
    do error = udp_bind(pcb, IP_ADDR_ANY,
                        port ? port : 0xC000 + LWIP_RAND() % 0x4000);
    while (error != ERR_OK && !port && ++tries < 20);
    if (error != ERR_OK) {
        udp_remove(pcb);
        return ERR_ACCESS;
    }
    s->pcb   = pcb;
    s->owner = exec_level();
    s->count = 0;
    udp_recv(pcb, udp_received, s);
    return n;
}

int net_udp_send(const struct udp_packet *packet)
{
    struct socket *s = find_socket(packet->socket);
    if (!s) return ERR_HANDLE;
    if (packet->size > UDP_MAX || packet->port < 1 || packet->port > 0xFFFF)
        return ERR_INVALID;
    net_poll();
    ip_addr_t to;
    ip_addr_set_zero_ip4(&to);
    __builtin_memcpy(ip_2_ip4(&to), packet->ip, 4);
    if (!ip4_addr_isloopback(ip_2_ip4(&to)) && !have_address())
        return ERR_NETWORK;

    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, packet->size, PBUF_RAM);
    if (!p) return ERR_MEMORY;
    if (packet->size) pbuf_take(p, packet->data, packet->size);
    err_t error = udp_sendto(s->pcb, p, &to, packet->port);
    pbuf_free(p);
    return error == ERR_OK ? 0 : ERR_NETWORK;
}

int net_udp_receive(struct udp_packet *packet)
{
    struct socket *s = find_socket(packet->socket);
    if (!s) return ERR_HANDLE;
    uint64_t start = micros();
    net_poll();
    while (s->count == 0) {
        if (micros() - start >= (uint64_t)packet->timeout * 1000)
            return ERR_NO_ANSWER;
        keep_waiting();                 // also calls net_poll()
    }
    struct pbuf *p = s->queue[0].p;
    copy_ip(packet->ip, &s->queue[0].ip);
    packet->port = s->queue[0].port;
    if (packet->size > p->tot_len) packet->size = p->tot_len;
    pbuf_copy_partial(p, packet->data, packet->size, 0);
    drop_first(s);
    return 0;
}

int net_udp_close(int n)
{
    struct socket *s = find_socket(n);
    if (!s) return ERR_HANDLE;
    close_socket(s);
    return 0;
}

// ---- TCP ----

#define CONNECTIONS 16              // for all programs, also those that listen

static struct connection {
    int      used;
    unsigned owner;                 // level of the program
    int      listening;             // only waits for others, the rest is for its pcb
    struct connection *from;        // has come in there, not fetched yet. Otherwise 0
    struct connection *service;     // the socket of a service where it has come in, or
                                    // this one is the socket itself
    int      served;                // of a service: its program has fetched somebody
    uint64_t since;                 // when it has come in
    ip4_addr_t ip;                  // the other side
    uint16_t port;
    int      closing;               // we send nothing more
    struct tcp_pcb *pcb;            // 0 = lwIP has given up the connection
    int      connected;
    int      finished;              // the other side sends nothing more
    int      error;                 // why there is no pcb any more
    struct pbuf *data;              // received, but not fetched yet
    uint32_t taken;                 // so many bytes of the first buffer are fetched
} connections[CONNECTIONS];

// lwIP does the rest alone. It does not tell when a pcb is gone after both sides have
// finished, so do not keep it until then
static void let_go(struct connection *c)
{
    tcp_arg(c->pcb, 0);
    tcp_recv(c->pcb, 0);
    tcp_err(c->pcb, 0);
    c->pcb = 0;
    c->error = ERR_BROKEN;
}

static err_t tcp_connected(void *arg, struct tcp_pcb *pcb, err_t error)
{
    (void)pcb;
    (void)error;
    ((struct connection *)arg)->connected = 1;
    return ERR_OK;
}

// There cannot be more than TCP_WND bytes, because we only make room for new ones
// when the program fetches them
static err_t tcp_received(void *arg, struct tcp_pcb *pcb, struct pbuf *p,
                          err_t error)
{
    (void)pcb;
    (void)error;
    struct connection *c = arg;
    if (!p) {
        c->finished = 1;
        if (c->closing) let_go(c);
    } else if (c->data) {
        pbuf_cat(c->data, p);
    } else {
        c->data = p;
    }
    return ERR_OK;
}

// The pcb no longer exists when lwIP calls this
static void tcp_failed(void *arg, err_t error)
{
    struct connection *c = arg;
    c->pcb = 0;
    c->error = error == ERR_RST && !c->connected ? ERR_REFUSED
               : error == ERR_ABRT && !c->connected ? ERR_NO_ANSWER : ERR_BROKEN;
}

static void close_connection(struct connection *c)
{
    if (c->listening) {
        for (int i = 0; i < CONNECTIONS; i++)   // nobody will fetch these any more
            if (connections[i].used && connections[i].from == c)
                close_connection(&connections[i]);
        tcp_close(c->pcb);
        c->pcb = 0;
    }
    if (c->pcb) {
        tcp_arg(c->pcb, 0);
        tcp_recv(c->pcb, 0);
        tcp_err(c->pcb, 0);
        // lwIP sends the rest and closes. Without memory for that, break it off
        if (!c->connected || tcp_close(c->pcb) != ERR_OK) tcp_abort(c->pcb);
    }
    if (c->data) pbuf_free(c->data);
    c->data = 0;
    c->pcb  = 0;
    c->used = 0;
}

// Break it off, then the other side knows that something is wrong
static void refuse(struct connection *c)
{
    c->connected = 0;
    close_connection(c);
}

static struct connection *find_any(int n)
{
    if (n < 0 || n >= CONNECTIONS || !connections[n].used || connections[n].from
        || connections[n].owner != exec_level()) return 0;
    return &connections[n];
}

static struct connection *find_connection(int n)
{
    struct connection *c = find_any(n);
    return c && !c->listening ? c : 0;
}

static struct connection *free_connection(void)
{
    for (int i = 0; i < CONNECTIONS; i++)
        if (!connections[i].used) return &connections[i];
    return 0;
}

static void take_pcb(struct connection *c, struct tcp_pcb *pcb)
{
    c->pcb  = pcb;
    c->used = 1;
    tcp_arg(pcb, c);
    tcp_recv(pcb, tcp_received);
    tcp_err(pcb, tcp_failed);
}

int net_tcp_connect(const struct tcp_connect *to)
{
    if (to->port < 1 || to->port > 0xFFFF || to->our_port > 0xFFFF)
        return ERR_INVALID;
    net_poll();
    ip_addr_t ip;
    ip_addr_set_zero_ip4(&ip);
    __builtin_memcpy(ip_2_ip4(&ip), to->ip, 4);
    if (!running || (!ip4_addr_isloopback(ip_2_ip4(&ip)) && !have_address()))
        return ERR_NETWORK;

    struct connection *c = free_connection();
    if (!c) return ERR_TOO_MANY;
    struct tcp_pcb *pcb = tcp_new();
    if (!pcb) return ERR_MEMORY;
    if (to->our_port && tcp_bind(pcb, IP_ADDR_ANY, to->our_port) != ERR_OK) {
        tcp_abort(pcb);
        return ERR_ACCESS;
    }
    *c = (struct connection){ .owner = exec_level(), .ip = *ip_2_ip4(&ip),
                              .port = to->port };
    take_pcb(c, pcb);
    int result = 0;
    uint64_t start = micros();
    if (tcp_connect(c->pcb, &ip, to->port, tcp_connected) != ERR_OK)
        result = ERR_NETWORK;
    while (!result && !c->connected && (to->timeout || !c->pcb)) {
        if (!c->pcb) result = c->error;
        else if (micros() - start > (uint64_t)to->timeout * 1000)
            result = ERR_NO_ANSWER;
        else keep_waiting();            // also calls net_poll()
    }
    if (!result) return c - connections;
    close_connection(c);
    return result;
}

int net_tcp_send(const struct tcp_data *data)
{
    struct connection *c = find_connection(data->socket);
    if (!c) return ERR_HANDLE;
    const uint8_t *from = data->data;
    uint32_t left = data->size;
    uint64_t start = micros();
    while (left > 0) {
        if (!c->pcb) return c->error;
        if (c->closing) return ERR_ACCESS;
        uint32_t part = tcp_sndbuf(c->pcb);
        if (part > left) part = left;
        if (part && tcp_write(c->pcb, from, part, TCP_WRITE_FLAG_COPY
                              | (part < left ? TCP_WRITE_FLAG_MORE : 0)) == ERR_OK) {
            tcp_output(c->pcb);
            from += part;
            left -= part;
            start = micros();
            continue;
        }
        if (micros() - start >= (uint64_t)data->timeout * 1000) return ERR_NO_ANSWER;
        keep_waiting();                 // also calls net_poll()
    }
    return 0;
}

int net_tcp_receive(struct tcp_data *data)
{
    struct connection *c = find_connection(data->socket);
    if (!c) return ERR_HANDLE;
    if (data->size == 0) return ERR_INVALID;
    uint64_t start = micros();
    net_poll();
    while (!c->data) {
        if (c->finished) {
            data->size = 0;
            return 0;
        }
        if (!c->pcb) return c->error;
        if (micros() - start >= (uint64_t)data->timeout * 1000) return ERR_NO_ANSWER;
        keep_waiting();                 // also calls net_poll()
    }

    uint8_t *to = data->data;
    uint32_t size = 0;
    while (c->data && size < data->size) {
        struct pbuf *p = c->data;
        uint32_t part = p->len - c->taken;
        if (part > data->size - size) part = data->size - size;
        __builtin_memcpy(to + size, (uint8_t *)p->payload + c->taken, part);
        size += part;
        c->taken += part;
        if (c->taken < p->len) break;
        c->taken = 0;
        c->data = p->next;              // free the first one, keep the others
        if (p->next) pbuf_ref(p->next);
        pbuf_free(p);
    }
    data->size = size;
    if (c->pcb) tcp_recved(c->pcb, size);       // now there is room again
    return 0;
}

int net_tcp_finish(int n)
{
    struct connection *c = find_connection(n);
    if (!c) return ERR_HANDLE;
    if (c->closing) return 0;
    if (!c->pcb) return c->error;
    if (!c->connected || tcp_shutdown(c->pcb, 0, 1) != ERR_OK) return ERR_NETWORK;
    c->closing = 1;
    if (c->finished) let_go(c);
    return 0;
}

int net_tcp_info(struct tcp_info *info)
{
    struct connection *c = find_connection(info->socket);
    if (!c) return ERR_HANDLE;
    net_poll();
    copy_ip(info->ip, &c->ip);
    info->port      = c->port;
    info->connected = c->connected;
    info->received  = c->data ? c->data->tot_len - c->taken : 0;
    // Every packet needs up to two buffers, and there is only a limited number
    info->room      = c->pcb && c->connected && !c->closing
                      && tcp_sndqueuelen(c->pcb) < TCP_SND_QUEUELEN / 2
                      ? tcp_sndbuf(c->pcb) : 0;
    info->finished  = c->finished;
    info->error     = c->pcb || (c->finished && c->closing) ? 0 : c->error;
    return 0;
}

// ---- Listening ----

#define SERVICE_OWNER LEVELS        // no program has this level
#define SERVICE_QUEUE 8             // the other connections stay free for programs

// People waiting for any service
static int waiting_visitors(void)
{
    int n = 0;
    for (int i = 0; i < CONNECTIONS; i++)
        n += connections[i].used && connections[i].from && connections[i].service;
    return n;
}

// lwIP calls this when somebody has connected to us. Data may arrive before the
// program fetches the connection
static err_t tcp_came_in(void *arg, struct tcp_pcb *pcb, err_t error)
{
    struct connection *from = arg, *c = free_connection();
    if (error != ERR_OK || !pcb || !from) return ERR_VAL;
    if (!c || (from->service && waiting_visitors() >= SERVICE_QUEUE))
        return ERR_MEM;                 // then lwIP refuses it
    *c = (struct connection){ .owner = from->owner, .from = from, .connected = 1,
                              .service = from->service, .since = micros(),
                              .ip = *ip_2_ip4(&pcb->remote_ip),
                              .port = pcb->remote_port };
    take_pcb(c, pcb);
    return ERR_OK;
}

static int listen_for(uint32_t port, unsigned owner)
{
    if (port < 1 || port > 0xFFFF) return ERR_INVALID;
    if (!running) return ERR_NETWORK;
    struct connection *c = free_connection();
    if (!c) return ERR_TOO_MANY;
    struct tcp_pcb *pcb = tcp_new();
    if (!pcb) return ERR_MEMORY;
    ip_set_option(pcb, SOF_REUSEADDR);
    struct tcp_pcb *waiting_pcb = 0;
    err_t error = tcp_bind(pcb, IP_ADDR_ANY, port);
    if (error == ERR_OK)                // frees the old pcb if it works
        waiting_pcb = tcp_listen_with_backlog_and_err(pcb, CONNECTIONS, &error);
    if (!waiting_pcb) {
        tcp_abort(pcb);
        return error == ERR_USE ? ERR_ACCESS : ERR_MEMORY;
    }
    *c = (struct connection){ .used = 1, .owner = owner, .listening = 1,
                              .pcb = waiting_pcb };
    tcp_arg(waiting_pcb, c);
    tcp_accept(waiting_pcb, tcp_came_in);
    return c - connections;
}

int net_tcp_listen(uint32_t port)
{
    // The program of a service gets the socket that is there already
    if (port && port == (uint32_t)service_port())
        for (int i = 0; i < CONNECTIONS; i++) {
            struct connection *c = &connections[i];
            if (!c->used || c->service != c || c->owner != SERVICE_OWNER
                || c->pcb->local_port != port) continue;
            c->owner = exec_level();
            return i;
        }
    return listen_for(port, exec_level());
}

int net_tcp_accept(const struct tcp_accept *from)
{
    struct connection *c = find_any(from->socket);
    if (!c || !c->listening) return ERR_HANDLE;
    uint64_t start = micros();
    net_poll();
    for (;;) {
        for (int i = 0; i < CONNECTIONS; i++) {
            if (!connections[i].used || connections[i].from != c) continue;
            connections[i].from  = 0;
            connections[i].owner = exec_level();
            c->served = 1;
            return i;
        }
        if (micros() - start >= (uint64_t)from->timeout * 1000) return ERR_NO_ANSWER;
        keep_waiting();                 // also calls net_poll()
    }
}

int net_tcp_close(int n)
{
    struct connection *c = find_any(n);
    if (!c) return ERR_HANDLE;
    if (c->service == c) c->owner = SERVICE_OWNER;  // now the kernel listens again
    else                 close_connection(c);
    return 0;
}

// ---- Services ----

int net_service_open(uint32_t port)
{
    int n = listen_for(port, SERVICE_OWNER);
    if (n >= 0) connections[n].service = &connections[n];
    return n;
}

void net_service_close(int n)
{
    struct connection *c = &connections[n];
    for (int i = 0; i < CONNECTIONS; i++)
        if (&connections[i] != c && connections[i].service == c)
            connections[i].service = 0;
    close_connection(c);
}

int net_service_next(struct tcp_info *visitor)
{
    const struct connection *first = 0;
    for (int i = 0; i < CONNECTIONS; i++) {
        struct connection *c = &connections[i];
        if (!c->used || !c->from || !c->service) continue;
        if (!c->data && (!c->pcb || c->finished))
            close_connection(c);            // has gone again without a word
        else if (!first || c->since < first->since)
            first = c;
    }
    if (!first) return -1;
    copy_ip(visitor->ip, &first->ip);
    visitor->port = first->port;
    first->service->served = 0;
    return first->service - connections;
}

int net_service_served(int n)
{
    return connections[n].served;
}

void net_service_refuse(int n)
{
    for (int i = 0; i < CONNECTIONS; i++)
        if (connections[i].used && connections[i].from == &connections[n])
            refuse(&connections[i]);
}

// Nobody shall wait forever because the program of another service is running
static void refuse_late_visitors(void)
{
    for (int i = 0; i < CONNECTIONS; i++) {
        struct connection *c = &connections[i];
        if (c->used && c->from && c->service
            && micros() - c->since > SERVICE_PATIENCE * 1000000ull) refuse(c);
    }
}

void net_service_visitors(int n, struct service_info *info)
{
    uint64_t since = 0;
    for (int i = 0; i < CONNECTIONS; i++) {
        const struct connection *c = &connections[i];
        if (i == n || !c->used || c->service != &connections[n]) continue;
        if (c->from) {
            info->waiting++;
            continue;
        }
        info->connected++;
        if (since && c->since > since) continue;
        since = c->since;                   // tell about the first one
        copy_ip(info->ip, &c->ip);
        info->other_port = c->port;
    }
}

void net_close_all(unsigned owner)
{
    for (int i = 0; i < SOCKETS; i++)
        if (sockets[i].pcb && sockets[i].owner == owner) close_socket(&sockets[i]);
    for (int i = 0; i < CONNECTIONS; i++) {
        struct connection *c = &connections[i];
        if (!c->used || c->owner != owner) continue;
        if (c->service == c) c->owner = SERVICE_OWNER;
        else                 close_connection(c);
    }
    if (answer.owner == owner) answer.waiting = 0;
    if (capture.owner == owner) capture.keep = capture.owner = capture.used = 0;
}
