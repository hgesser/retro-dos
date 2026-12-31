// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// genet.c: network controller of type Broadcom GENET
//
// Broadcom has not published a description. Registers and bits as in the drivers of
// U-Boot (drivers/net/bcmgenet.c) and Linux (drivers/net/ethernet/broadcom/genet).
//
// The lists of packets are not in memory but in the controller, 256 entries each
// for receiving and sending. Two counters of 16 bits belong to each list: how many
// packets have been put in (IN) and taken out (OUT). The controller can serve 17
// lists at the same time, we only use the last one

#include "bdos.h"
#include "bios.h"
#include "genet.h"
#include "log.h"
#include "phy.h"
#include "timer.h"

#define VERSION        0x0000       // bits 24-27: 6 means version 5
#define PORT           0x0004
#define RECEIVE_FLUSH  0x0008
#define LINES          0x008C       // the lines to the PHY
#define RECEIVE_CONTROL 0x0300
#define RECEIVE_LOST   0x0394       // counter: no room inside the controller
#define RECEIVE_SIZES  0x03B4
#define SEND_CONTROL   0x0600
#define COMMAND        0x0808
#define MAC_HIGH       0x080C       // first four bytes of our address
#define MAC_LOW        0x0810
#define LARGEST        0x0814       // size of a packet
#define SEND_FLUSH     0x0B34
#define RECEIVED       0x0C28       // counters, reading does not change them
#define BAD_CHECKSUM   0x0C38
#define BAD_ALIGNMENT  0x0C48
#define BAD_CODE       0x0C50
#define SENT           0x0CA8
#define COUNTERS       0x0D80
#define PHY_ACCESS     0x0E14
#define PHY_CONFIG     0x0E18
#define FILTERS        0x0E50       // for more addresses than our own

#define PORT_EXTERNAL  3            // the PHY is a chip of its own, 1000 Mbit/s

#define LINES_LINK     (1u << 4)    // there is a connection
#define LINES_MANUAL   (1u << 5)
#define LINES_RGMII    (1u << 6)
#define LINES_NO_DELAY (1u << 16)   // do not delay our clock when sending

#define STATUS_BLOCK   (1u << 0)    // *_CONTROL: 64 bytes in front of the packet
#define RECEIVE_SHIFT  (1u << 1)    // two bytes in front of the packet

#define COMMAND_SEND   (1u << 0)
#define COMMAND_RECEIVE (1u << 1)
#define COMMAND_SPEED(n) ((uint32_t)(n) << 2)   // 0 = 10, 1 = 100, 2 = 1000
#define COMMAND_NO_PAUSE (1u << 8 | 1u << 28)   // neither obey nor ask for pauses
#define COMMAND_HALF   (1u << 10)   // half duplex
#define COMMAND_RESET  (1u << 13)
#define COMMAND_LOOP   (1u << 15)   // use our own clock instead of the PHY's

#define COUNTERS_CLEAR 7u           // receiving, too short ones, sending

// PHY_ACCESS: bits 16-20 register, 21-25 address
#define ACCESS_WRITE   (1u << 26)
#define ACCESS_READ    (2u << 26)
#define ACCESS_FAILED  (1u << 28)
#define ACCESS_START   (1u << 29)   // stays 1 until it is finished
// Clock = 250 MHz / 2 / (n + 1). The Pi 400 needs at most 1.95 MHz, and this is
// also right for the Pi 4
#define PHY_CLOCK(n)   ((uint32_t)(n) << 4)

// ---- The lists ----

#define ENTRIES        256
#define ENTRY          12u          // bytes: state, address, upper half of it
#define ENTRY_STATE    0
#define ENTRY_ADDRESS  4
#define ENTRY_HIGH     8
#define LIST_RECEIVE   0x2000
#define LIST_SEND      0x4000
// Behind the entries: 17 blocks of settings, one per list, then common settings
#define LIST           16u          // the one we use
#define SETTINGS       (ENTRIES * ENTRY + LIST * 0x40)
#define COMMON         (ENTRIES * ENTRY + 17 * 0x40)

// Settings of a list. The controller counts entries in words of 4 bytes
#define CONTROLLER_AT  0x00         // entry the controller is working on
#define SEND_OUT       0x08
#define SEND_IN        0x0C
#define RECEIVE_IN     0x08         // upper half: packets without a free entry
#define RECEIVE_OUT    0x0C
#define LIST_SIZE      0x10
#define LIST_START     0x14
#define LIST_END       0x1C
#define SEND_DONE      0x24         // tell after so many packets
#define LIST_FLOW      0x28
#define WE_AT          0x2C         // entry we are working on

// Common settings
#define LISTS_USED     0x00
#define DMA_CONTROL    0x04
#define DMA_STATUS     0x08
#define DMA_BURST      0x0C
#define DMA_ON         (1u << 0)
#define DMA_LIST       (1u << (LIST + 1))
#define DMA_OFF        (1u << 0)    // in DMA_STATUS
#define BURST          8u           // more is not possible on the Pi 4

// State of an entry. Bits 16-27 are the size
#define STATE_OURS     0x8000u      // for the controller to fill
#define STATE_END      0x4000u
#define STATE_START    0x2000u
#define STATE_WHOLE    (STATE_START | STATE_END)
#define STATE_BAD      0x001Fu      // received, but damaged
#define STATE_SEND     (STATE_WHOLE | 0x3Fu << 7 | 0x0040u)     // add checksum

#define BUFFER         2048u
#define SMALLEST       60u          // size of a packet, fill shorter ones up
#define SHIFT          2u           // see RECEIVE_SHIFT
#define SEND_BUFFERS   (ENTRIES * BUFFER)
_Static_assert(2 * ENTRIES * BUFFER == GENET_MEMORY, "wrong size");

static uintptr_t genet;
static int       phy = -1;          // address, -1 = none
static uint64_t  memory;            // 0 = none
static uint32_t  received, sent;    // our side of the counters, 16 bits
static struct net_info link;        // what the controller is set up for
static uint64_t  last_look;         // at the cable
static uint32_t  dropped;           // counted by us
static uint32_t  lost_before, no_entry_before;

static uint32_t get(uint32_t reg)
{
    return *(volatile uint32_t *)(genet + reg);
}

static void set(uint32_t reg, uint32_t value)
{
    *(volatile uint32_t *)(genet + reg) = value;
}

// ---- PHY ----

static int phy_access(uint32_t command)
{
    set(PHY_ACCESS, command);
    set(PHY_ACCESS, command | ACCESS_START);
    uint64_t start = micros();
    uint32_t result;
    while ((result = get(PHY_ACCESS)) & ACCESS_START)
        if (micros() - start > 10000) return -1;
    return result & ACCESS_FAILED ? -1 : (int)(result & 0xFFFF);
}

static int read_phy(uint32_t address, uint32_t reg)
{
    return phy_access(ACCESS_READ | address << 21 | reg << 16);
}

static void write_phy(uint32_t address, uint32_t reg, uint16_t value)
{
    phy_access(ACCESS_WRITE | address << 21 | reg << 16 | value);
}

static const struct phy_bus bus = { read_phy, write_phy };

// ---- Start ----

// Stop one of the two directions. It finishes the packet it is working on
static void dma_stop(uint32_t list)
{
    set(list + COMMON + DMA_CONTROL, 0);
    uint64_t start = micros();
    while (!(get(list + COMMON + DMA_STATUS) & DMA_OFF))
        if (micros() - start > 5000) {
            log_text(LOG_WARN, "network", "the controller does not stop");
            return;
        }
}

int genet_open(uintptr_t base)
{
    uint32_t version;
    if (!probe_read(base + VERSION, &version) || (version >> 24 & 0xF) != 6)
        return 0;
    genet = base;
    set(COMMAND, get(COMMAND) & ~COMMAND_RECEIVE);
    dma_stop(LIST_SEND);
    dma_stop(LIST_RECEIVE);
    set(COMMAND, 0);
    return 1;
}

void genet_report(void)
{
    log_start(LOG_NOTICE, "network");
    print("GENET, version ");  print_hex(get(VERSION));
    print(", port ");         print_hex(get(PORT));
    print(", lines ");        print_hex(get(LINES));
    print(", received ");     print_hex(get(LIST_RECEIVE + SETTINGS + RECEIVE_IN));
    print(" ");               print_hex(get(LIST_RECEIVE + SETTINGS + RECEIVE_OUT));
    print(", sent ");         print_hex(get(LIST_SEND + SETTINGS + SEND_IN));
    print(" ");               print_hex(get(LIST_SEND + SETTINGS + SEND_OUT));
    log_end();
}

void genet_set_mac(const uint8_t *mac)
{
    set(MAC_HIGH, (uint32_t)mac[0] << 24 | mac[1] << 16 | mac[2] << 8 | mac[3]);
    set(MAC_LOW,  mac[4] << 8 | mac[5]);
}

static void reset(void)
{
    set(PORT, PORT_EXTERNAL);
    set(RECEIVE_FLUSH, get(RECEIVE_FLUSH) | 2);
    wait(10);
    set(RECEIVE_FLUSH, 0);
    wait(10);

    // During the reset it needs a clock, and the PHY may not deliver one
    set(COMMAND, 0);
    set(COMMAND, COMMAND_RESET | COMMAND_LOOP);
    wait(2);
    set(COMMAND, 0);

    set(COUNTERS, COUNTERS_CLEAR);
    set(COUNTERS, 0);
    set(LARGEST, 1536);
    set(FILTERS, 0);
    set(RECEIVE_CONTROL, (get(RECEIVE_CONTROL) & ~STATUS_BLOCK) | RECEIVE_SHIFT);
    set(SEND_CONTROL, get(SEND_CONTROL) & ~STATUS_BLOCK);
    set(RECEIVE_SIZES, 1);
    // When sending, we delay the clock, when receiving, the PHY does
    set(LINES, (get(LINES) & ~(LINES_LINK | LINES_MANUAL | LINES_NO_DELAY))
               | LINES_RGMII);
}

int genet_start(uint32_t address)
{
    reset();
    set(PHY_CONFIG, (get(PHY_CONFIG) & ~PHY_CLOCK(0x3F)) | PHY_CLOCK(63));
    uint64_t start = micros();
    while ((phy = phy_find(&bus, address)) < 0)
        if (micros() - start > 200000) return -1;
    uint32_t before;
    phy_delays(&bus, phy, 1, 0, &before);
    log_start(LOG_NOTICE, "network");
    print("delays of the PHY ");  print_hex(before);
    log_end();
    phy_start(&bus, phy);
    return 0;
}

// ---- Packets ----

// Everything written before must have arrived in memory, and nothing after it may
// be read earlier
static void barrier(void)
{
    asm volatile("dsb sy" : : : "memory");
}

static uint32_t entry(uint32_t list, uint32_t n)
{
    return list + n % ENTRIES * ENTRY;
}

// The counters keep their values after a start over the network. We cannot be sure
// to get them back to 0, so go on from where they are, with everything empty
static void list_setup(uint32_t list, uint32_t at)
{
    uint32_t position = at % ENTRIES * (ENTRY / 4);
    set(list + SETTINGS + LIST_START, 0);
    set(list + SETTINGS + LIST_END, ENTRIES * (ENTRY / 4) - 1);
    set(list + SETTINGS + CONTROLLER_AT, position);
    set(list + SETTINGS + WE_AT, position);
    set(list + SETTINGS + LIST_SIZE, ENTRIES << 16 | BUFFER);
    set(list + COMMON + DMA_BURST, BURST);
    set(list + COMMON + LISTS_USED, 1u << LIST);
}

void genet_use_memory(uint64_t where)
{
    memory = where;
    set(SEND_FLUSH, 1);
    wait(10);
    set(SEND_FLUSH, 0);

    for (uint32_t i = 0; i < ENTRIES; i++) {
        uint64_t a = memory + i * BUFFER;
        set(entry(LIST_RECEIVE, i) + ENTRY_ADDRESS, (uint32_t)a);
        set(entry(LIST_RECEIVE, i) + ENTRY_HIGH, a >> 32);
        set(entry(LIST_RECEIVE, i) + ENTRY_STATE, BUFFER << 16 | STATE_OURS);
    }
    uint32_t in = get(LIST_RECEIVE + SETTINGS + RECEIVE_IN);
    received = in & 0xFFFF;
    no_entry_before = in >> 16;
    set(LIST_RECEIVE + SETTINGS + RECEIVE_OUT, received);
    list_setup(LIST_RECEIVE, received);
    // Limits for asking the other end to pause. We do not do that, see genet_poll()
    set(LIST_RECEIVE + SETTINGS + LIST_FLOW, 5u << 16 | ENTRIES / 16);

    sent = get(LIST_SEND + SETTINGS + SEND_OUT) & 0xFFFF;
    set(LIST_SEND + SETTINGS + SEND_IN, sent);
    list_setup(LIST_SEND, sent);
    set(LIST_SEND + SETTINGS + SEND_DONE, 1);
    set(LIST_SEND + SETTINGS + LIST_FLOW, 0);

    lost_before = get(RECEIVE_LOST);
    barrier();
    set(LIST_SEND + COMMON + DMA_CONTROL, DMA_LIST | DMA_ON);
    set(LIST_RECEIVE + COMMON + DMA_CONTROL, DMA_LIST | DMA_ON);
    link.state = NET_DOWN;
    genet_poll();
}

static void update_counters(void)
{
    uint32_t lost = get(RECEIVE_LOST);
    uint32_t no_entry = get(LIST_RECEIVE + SETTINGS + RECEIVE_IN) >> 16;
    dropped += lost - lost_before + ((no_entry - no_entry_before) & 0xFFFF);
    lost_before = lost;
    no_entry_before = no_entry;
}

// The PHY agrees on the speed by itself. Then the controller has to follow
void genet_poll(void)
{
    if (phy < 0 || !memory) return;
    last_look = micros();
    update_counters();
    struct net_info now = { 0 };
    phy_state(&bus, phy, &now);
    if (now.state == link.state && now.speed == link.speed
        && now.full_duplex == link.full_duplex) return;

    link = now;
    set(COMMAND, get(COMMAND) & ~(COMMAND_SEND | COMMAND_RECEIVE));
    if (link.state != NET_UP) {
        set(LINES, get(LINES) & ~LINES_LINK);
        return;
    }
    set(LINES, get(LINES) | LINES_LINK);
    // While a program computes, nobody fetches packets. If the controller asked for
    // a pause then, this could hold up others on the network. Better lose packets
    uint32_t command = COMMAND_SPEED(link.speed == 1000 ? 2 : link.speed == 100)
                       | COMMAND_NO_PAUSE
                       | (link.full_duplex ? 0 : COMMAND_HALF);
    set(COMMAND, command);
    set(COMMAND, command | COMMAND_SEND | COMMAND_RECEIVE);
}

static int connected(void)
{
    if (micros() - last_look > 1000000) genet_poll();
    return memory && link.state == NET_UP;
}

int genet_send(const void *data, uint32_t size)
{
    if (size < 14 || size > NET_FRAME) return ERR_INVALID;
    if (!connected()) return ERR_NETWORK;

    // Wait for a free entry. Even with 10 Mbit/s a packet only takes 1.3 ms
    uint64_t start = micros();
    while (((sent - get(LIST_SEND + SETTINGS + SEND_OUT)) & 0xFFFF) >= ENTRIES)
        if (micros() - start > 10000) return ERR_NETWORK;

    uint64_t a = memory + SEND_BUFFERS + sent % ENTRIES * BUFFER;
    __builtin_memcpy((void *)a, data, size);
    if (size < SMALLEST) {
        __builtin_memset((void *)(a + size), 0, SMALLEST - size);
        size = SMALLEST;
    }
    barrier();
    uint32_t e = entry(LIST_SEND, sent);
    set(e + ENTRY_ADDRESS, (uint32_t)a);
    set(e + ENTRY_HIGH, a >> 32);
    set(e + ENTRY_STATE, size << 16 | STATE_SEND);
    sent = (sent + 1) & 0xFFFF;
    set(LIST_SEND + SETTINGS + SEND_IN, sent);      // now it starts
    return 0;
}

int genet_receive(void *data, uint32_t room)
{
    if (!connected()) return ERR_NETWORK;
    while (received != (get(LIST_RECEIVE + SETTINGS + RECEIVE_IN) & 0xFFFF)) {
        barrier();
        uint32_t state = get(entry(LIST_RECEIVE, received) + ENTRY_STATE);
        uint32_t size = state >> 16 & 0xFFF;
        int usable = (state & STATE_WHOLE) == STATE_WHOLE && !(state & STATE_BAD)
                     && size > SHIFT && size - SHIFT <= room;
        if (usable)
            __builtin_memcpy(data, (const void *)(memory + received % ENTRIES
                                                  * BUFFER + SHIFT), size - SHIFT);
        barrier();
        received = (received + 1) & 0xFFFF;
        set(LIST_RECEIVE + SETTINGS + RECEIVE_OUT, received);   // free again
        if (usable) return size - SHIFT;
    }
    return 0;
}

void genet_info(struct net_info *info)
{
    if (phy < 0) {
        info->state = NET_NO_PHY;
        return;
    }
    info->phy_address = phy;
    info->phy_id = phy_id(&bus, phy);
    phy_state(&bus, phy, info);
    if (!memory) return;
    update_counters();
    info->sent     = get(SENT);
    info->received = get(RECEIVED);
    info->damaged  = get(BAD_CHECKSUM) + get(BAD_ALIGNMENT) + get(BAD_CODE);
    info->dropped  = dropped;
}
