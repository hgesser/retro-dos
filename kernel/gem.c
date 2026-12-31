// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// gem.c: network controller of type Cadence GEM
//
// Registers and their values as in Linux (drivers/net/ethernet/cadence/macb.h
// and macb_main.c)
//
// Two lists in memory describe the packets, one for each direction. Every entry
// belongs either to us or to the controller, a bit in it says to whom. The
// controller works through both lists by itself, we look at them when we have
// time. Up to then the packets wait in memory

#include "bdos.h"
#include "bios.h"
#include "gem.h"
#include "log.h"
#include "phy.h"
#include "timer.h"

#define REG(offset)  (*(volatile uint32_t *)(gem + (offset)))
#define CONTROL      0x000
#define CONFIG       0x004
#define STATUS       0x008
#define MODE         0x00C
#define DMA          0x010
#define SEND_STATUS  0x014
#define RECEIVE_LIST 0x018          // addresses of the lists, lower half
#define SEND_LIST    0x01C
#define RECEIVE_STATUS 0x020
#define PHY_ACCESS   0x034
#define PIPES        0x054          // accesses to memory at the same time
#define MAC_LOW      0x088          // first four bytes, writing them switches
#define MAC_HIGH     0x08C          // the address off, the last two back on
#define SENT         0x108          // counters, reading sets them to 0
#define RECEIVED     0x158
#define BAD_CHECKSUM 0x190
#define BAD_SYMBOL   0x198
#define BAD_LENGTH   0x19C
#define NO_BUFFER    0x1A0
#define TOO_SLOW     0x1A4
#define SEND_LIST_HIGH    0x4C8
#define RECEIVE_LIST_HIGH 0x4D4
#define VERSION      0x0FC          // bits 16-27: type, from 2 on a GEM
#define DESIGN1      0x280          // what this controller can do
#define DESIGN6      0x294

#define CONTROL_RECEIVE (1u << 2)
#define CONTROL_SEND (1u << 3)
#define CONTROL_PHY  (1u << 4)      // the lines to the PHY are on
#define CONTROL_CLEAR (1u << 5)     // set the counters to 0
#define CONTROL_GO   (1u << 9)      // look at the list of packets to send

#define CONFIG_100   (1u << 0)      // speed, neither bit = 10 Mbit/s
#define CONFIG_1000  (1u << 10)
#define CONFIG_FULL  (1u << 1)      // full duplex
#define CONFIG_LARGE (1u << 8)      // up to 1536 bytes
#define CONFIG_NO_CHECKSUM (1u << 17)   // do not store it, it is checked anyway
#define CONFIG_BUS(n) ((uint32_t)(n) << 21) // width: 0 = 32, 1 = 64, 2 = 128

#define MODE_RGMII   (1u << 0)      // kind of the lines to the PHY
#define SENDING      (1u << 3)      // SEND_STATUS
#define LIST_FULL    (1u << 0)      // RECEIVE_STATUS: no entry was free

// DMA: accesses of 16 words, all of the internal memory, size of the buffers
// in 64 bytes, addresses with 64 bits
#define DMA_SETUP    (16u | 7u << 8 | (BUFFER / 64) << 16 | 1u << 30)
#define PIPES_SETUP  (8u | 8u << 8 | 1u << 16)
#define STATUS_IDLE  (1u << 2)      // nothing is on its way to the PHY
#define PHY_CLOCK(n) ((uint32_t)(n) << 18)
#define PHY_CLOCK_96 5              // divide 200 MHz by 96, at most 2.5 allowed

// PHY_ACCESS: always these bits, then the direction, address and register
#define ACCESS       (1u << 30 | 2u << 16)
#define ACCESS_READ  (2u << 28)
#define ACCESS_WRITE (1u << 28)

#define BUFFER       2048u          // room for a packet
#define RECEIVE_MAX  512            // entries of the lists
#define SEND_MAX     16

struct entry {
    volatile uint32_t address;      // lowest bits when receiving: see below
    volatile uint32_t state;
    volatile uint32_t address_high;
    volatile uint32_t reserved;
};
#define RECEIVE_OURS (1u << 0)      // in address: there is a packet for us
#define RECEIVE_LAST (1u << 1)      // the list starts again after this entry
#define RECEIVE_SIZE 0x1FFFu        // in state
#define RECEIVE_WHOLE (3u << 14)    // start and end are both in this buffer
#define SEND_END     (1u << 15)     // in state, bits 0-13 are the size
#define SEND_LAST    (1u << 30)
#define SEND_OURS    (1u << 31)     // sent, or nothing to send

// What is where in the memory for packets
struct lists {
    struct entry receive[RECEIVE_MAX];
    struct entry send[SEND_MAX];
};
#define RECEIVE_BUFFERS 0x10000
#define SEND_BUFFERS    (RECEIVE_BUFFERS + RECEIVE_MAX * BUFFER)
_Static_assert(sizeof(struct lists) <= RECEIVE_BUFFERS, "lists too long");
_Static_assert(SEND_BUFFERS + SEND_MAX * BUFFER <= GEM_MEMORY, "no room");

static uintptr_t gem;
static int       phy = -1;          // address, -1 = none
static uint64_t  memory, dma_offset;    // 0 = no memory
static uint32_t  next_receive, next_send;
static struct net_info link;        // what the controller is set up for
static uint64_t  last_look;         // at the cable
static struct { uint32_t sent, received, damaged, dropped; } count;

static int phy_idle(void)
{
    uint64_t start = micros();
    while (!(REG(STATUS) & STATUS_IDLE))
        if (micros() - start > 10000) return 0;
    return 1;
}

static int read_phy(uint32_t address, uint32_t reg)
{
    if (!phy_idle()) return -1;
    REG(PHY_ACCESS) = ACCESS | ACCESS_READ | address << 23 | reg << 18;
    return phy_idle() ? (int)(REG(PHY_ACCESS) & 0xFFFF) : -1;
}

static void write_phy(uint32_t address, uint32_t reg, uint16_t value)
{
    if (!phy_idle()) return;
    REG(PHY_ACCESS) = ACCESS | ACCESS_WRITE | address << 23 | reg << 18 | value;
    phy_idle();
}

static const struct phy_bus bus = { read_phy, write_phy };

int gem_open(uintptr_t base)
{
    uint32_t version;
    if (!probe_read(base + VERSION, &version) || version == 0xFFFFFFFF
        || (version >> 16 & 0xFFF) < 2) return 0;
    gem = base;
    REG(CONTROL) = 0;
    (void)REG(CONTROL);             // only go on once it has arrived
    return 1;
}

void gem_report(void)
{
    log_start(LOG_NOTICE, "network");
    print("GEM, version ");  print_hex(REG(VERSION));
    print(", config ");    print_hex(REG(CONFIG));
    print(", status ");    print_hex(REG(STATUS));
    print(", design ");    print_hex(REG(DESIGN1));
    print(" ");            print_hex(REG(DESIGN6));
    log_end();
}

int gem_get_mac(uint8_t *mac)
{
    uint32_t low = REG(MAC_LOW), high = REG(MAC_HIGH);
    for (int i = 0; i < 4; i++) mac[i] = low >> 8 * i;
    for (int i = 0; i < 2; i++) mac[4 + i] = high >> 8 * i;
    return (low != 0 || (high & 0xFFFF) != 0) && !(mac[0] & 1);
}

void gem_set_mac(const uint8_t *mac)
{
    REG(MAC_LOW)  = (uint32_t)mac[3] << 24 | mac[2] << 16 | mac[1] << 8 | mac[0];
    REG(MAC_HIGH) = mac[5] << 8 | mac[4];
}

int gem_start(uint32_t address)
{
    REG(CONFIG)  = (REG(CONFIG) & ~PHY_CLOCK(7)) | PHY_CLOCK(PHY_CLOCK_96);
    REG(CONTROL) = CONTROL_PHY;
    // After a reset the PHY needs a moment
    uint64_t start = micros();
    while ((phy = phy_find(&bus, address)) < 0)
        if (micros() - start > 200000) return -1;
    uint32_t before;
    phy_delays(&bus, phy, 1, 1, &before);
    log_start(LOG_NOTICE, "network");
    print("delays of the PHY ");  print_hex(before);
    log_end();
    phy_start(&bus, phy);
    return 0;
}

// ---- Packets ----

static struct lists *lists(void)
{
    return (struct lists *)memory;
}

// Everything written before must have arrived in memory
static void barrier(void)
{
    asm volatile("dsb sy" : : : "memory");
}

static void fill_lists(void)
{
    struct lists *l = lists();
    for (uint32_t i = 0; i < RECEIVE_MAX; i++) {
        uint64_t a = memory + RECEIVE_BUFFERS + i * BUFFER + dma_offset;
        l->receive[i].state = 0;
        l->receive[i].address_high = a >> 32;
        l->receive[i].address = (uint32_t)a
                                | (i == RECEIVE_MAX - 1 ? RECEIVE_LAST : 0);
    }
    for (uint32_t i = 0; i < SEND_MAX; i++) {
        uint64_t a = memory + SEND_BUFFERS + i * BUFFER + dma_offset;
        l->send[i].address = (uint32_t)a;
        l->send[i].address_high = a >> 32;
        l->send[i].state = SEND_OURS | (i == SEND_MAX - 1 ? SEND_LAST : 0);
    }
    next_receive = next_send = 0;
    barrier();
    uint64_t a = memory + dma_offset + __builtin_offsetof(struct lists, receive);
    REG(RECEIVE_LIST)      = (uint32_t)a;
    REG(RECEIVE_LIST_HIGH) = a >> 32;
    a = memory + dma_offset + __builtin_offsetof(struct lists, send);
    REG(SEND_LIST)         = (uint32_t)a;
    REG(SEND_LIST_HIGH)    = a >> 32;
}

void gem_use_memory(uint64_t where, uint64_t offset)
{
    memory = where;
    dma_offset = offset;
    uint32_t width = REG(DESIGN1) >> 25 & 7;        // 4 = 128 bits
    REG(CONFIG) = PHY_CLOCK(PHY_CLOCK_96) | CONFIG_LARGE | CONFIG_NO_CHECKSUM
                  | CONFIG_BUS(width >> 1);
    REG(MODE)   = MODE_RGMII;
    REG(DMA)    = DMA_SETUP;
    REG(PIPES)  = PIPES_SETUP;
    REG(CONTROL) |= CONTROL_CLEAR;
    link.state = NET_DOWN;
    gem_poll();
}

static void update_counters(void)
{
    count.sent     += REG(SENT);
    count.received += REG(RECEIVED);
    count.damaged  += REG(BAD_CHECKSUM) + REG(BAD_SYMBOL) + REG(BAD_LENGTH);
    count.dropped  += REG(NO_BUFFER) + REG(TOO_SLOW);
}

// The PHY agrees on the speed by itself. Then the controller has to follow
void gem_poll(void)
{
    if (phy < 0 || !memory) return;
    last_look = micros();
    update_counters();
    struct net_info now = { 0 };
    phy_state(&bus, phy, &now);
    if (now.state == link.state && now.speed == link.speed
        && now.full_duplex == link.full_duplex) return;

    link = now;
    REG(CONTROL) &= ~(CONTROL_RECEIVE | CONTROL_SEND);
    if (link.state != NET_UP) return;
    REG(CONFIG) = (REG(CONFIG) & ~(CONFIG_100 | CONFIG_1000 | CONFIG_FULL))
                  | (link.speed == 1000 ? CONFIG_1000 : 0)
                  | (link.speed == 100 ? CONFIG_100 : 0)
                  | (link.full_duplex ? CONFIG_FULL : 0);
    fill_lists();
    REG(CONTROL) |= CONTROL_RECEIVE | CONTROL_SEND;
}

static int connected(void)
{
    if (micros() - last_look > 1000000) gem_poll();
    return memory && link.state == NET_UP;
}

// 1 = everything is sent. SENDING alone does not tell: it may still be 0 shortly
// after CONTROL_GO. The driver of Linux also warns that CONTROL_GO can get lost. Then the
// last packet stays in the list although nothing is being sent: say it again
#define GO_AGAIN 50                 // microseconds, it needs a moment to start
static uint64_t last_go;

static int all_sent(void)
{
    uint32_t last = (next_send + SEND_MAX - 1) % SEND_MAX;
    int sending = (REG(SEND_STATUS) & SENDING) != 0;
    if (lists()->send[last].state & SEND_OURS) return !sending;
    if (!sending && micros() - last_go > GO_AGAIN) {
        barrier();
        REG(CONTROL) |= CONTROL_GO;
        last_go = micros();
    }
    return 0;
}

int gem_send(const void *data, uint32_t size)
{
    if (size < 14 || size > NET_FRAME) return ERR_INVALID;
    if (!connected()) return ERR_NETWORK;

    // The controller must have finished the last one, otherwise it could stop
    // just before it sees the new one. Even with 10 Mbit/s a packet only takes
    // 1.3 ms
    struct entry *e = &lists()->send[next_send];
    uint64_t start = micros();
    while (!all_sent())
        if (micros() - start > 10000) {
            link.state = NET_DOWN;          // set it up again
            return ERR_NETWORK;
        }

    __builtin_memcpy((void *)(memory + SEND_BUFFERS + next_send * BUFFER), data,
                     size);
    barrier();
    int last = next_send == SEND_MAX - 1;
    e->state = size | SEND_END | (last ? SEND_LAST : 0);
    barrier();
    REG(CONTROL) |= CONTROL_GO;
    last_go = micros();
    next_send = last ? 0 : next_send + 1;
    return 0;
}

int gem_receive(void *data, uint32_t room)
{
    if (!connected()) return ERR_NETWORK;
    all_sent();
    for (;;) {
        struct entry *e = &lists()->receive[next_receive];
        uint32_t address = e->address;
        if (!(address & RECEIVE_OURS)) break;
        asm volatile("dmb sy" : : : "memory");      // only now read the rest
        uint32_t state = e->state, size = state & RECEIVE_SIZE;
        int usable = (state & RECEIVE_WHOLE) == RECEIVE_WHOLE && size <= room;
        if (usable)
            __builtin_memcpy(data, (const void *)(memory + RECEIVE_BUFFERS
                                                  + next_receive * BUFFER), size);
        barrier();
        e->address = address & ~RECEIVE_OURS;       // free for the next packet
        next_receive = (next_receive + 1) % RECEIVE_MAX;
        if (usable) return size;
    }
    // Everything is read. If the list was full, the controller should look again
    if (REG(RECEIVE_STATUS) & LIST_FULL) {
        barrier();
        REG(RECEIVE_STATUS) = LIST_FULL;
        REG(CONTROL) = REG(CONTROL);
    }
    return 0;
}

void gem_info(struct net_info *info)
{
    info->state = NET_NO_PHY;
    if (phy < 0) return;
    gem_poll();
    info->phy_address = phy;
    info->phy_id = phy_id(&bus, phy);
    phy_state(&bus, phy, info);
    info->sent     = count.sent;
    info->received = count.received;
    info->damaged  = count.damaged;
    info->dropped  = count.dropped;
}
