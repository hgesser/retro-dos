// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemunet.c: the network adapter of "make run", a USB device
//
// The registers of the USB controller are as in Linux (drivers/usb/dwc2/hw.h). This
// is not a driver for real USB devices: it knows only this one (usb-net of QEMU),
// directly at the controller, and leaves out what QEMU does not need. The device
// speaks CDC Ethernet, so packets go over the cable just as they are

#include "bdos.h"
#include "bios.h"
#include "mmu.h"
#include "qemunet.h"
#include "timer.h"

#define REG(offset) (*(volatile uint32_t *)(base + (offset)))
#define AHB_CONFIG  0x008
#define RESET       0x010
#define ID          0x040
#define HOST_CONFIG 0x400
#define PORT        0x440
// Every transfer needs a channel
#define CHANNEL(n)  (0x500 + 0x20 * (n))
#define SETTINGS    0x00
#define EVENTS      0x08
#define SIZES       0x10
#define ADDRESS     0x14

#define AHB_DMA        (1u << 5)
#define RESET_NOW      (1u << 0)
#define ID_MASK        0xFFFF0000
#define ID_DWC2        0x4F540000   // "OT"
#define PORT_CONNECTED (1u << 0)
#define PORT_ENABLED   (1u << 2)    // writing 1 turns it off
#define PORT_CHANGES   (1u << 1 | 1u << 3 | 1u << 5)
#define PORT_RESET     (1u << 8)
#define PORT_POWER     (1u << 12)
#define SET_IN         (1u << 15)
#define SET_BULK       (2u << 18)
#define SET_ON         (1u << 31)
#define EVENT_DONE     (1u << 0)
#define EVENT_HALTED   (1u << 1)
#define EVENT_BAD      (1u << 2 | 1u << 3 | 0x780)  // bus error, refused, broken
#define SIZE_MASK      0x7FFFF
#define KIND_DATA0     0u
#define KIND_DATA1     2u
#define KIND_SETUP     3u

#define BUS_MEMORY  0xC0000000u     // our memory, as the devices see it
#define PIECE       64              // largest packet on USB
#define DEVICE      1               // address that we give the device
#define DATA_PIPE   2               // its number for packets, in both directions
#define MAC_TEXT    3               // the text with its address
#define CHANNEL_RECEIVE 1
#define ROOM        (24 * PIECE)    // for one packet, NET_FRAME is 1514
#define TIMEOUT     1000000         // microseconds

static uintptr_t base;
static int found = 0;
static uint8_t mac[6];
static uint8_t dns[4];                  // 0 = use the one from DHCP
static uint32_t sent, received;
static uint32_t in_used = 0;            // bytes of a packet that is arriving
static uint32_t kind_send = KIND_DATA0, kind_receive = KIND_DATA0;

static FOR_DEVICES(64) uint8_t setup[8];
static FOR_DEVICES(64) uint8_t out[ROOM];
static FOR_DEVICES(64) uint8_t in[ROOM];

// Transfer one piece. QEMU does this at once, but waits after each one if there are
// several in a row
static void start(int channel, uint32_t settings, uint32_t kind, volatile void *data,
                  uint32_t size)
{
    uintptr_t c = CHANNEL(channel);
    asm volatile("dsb sy");
    REG(c + EVENTS)   = 0xFFFFFFFF;
    REG(c + SIZES)    = kind << 29 | 1u << 19 | size;
    REG(c + ADDRESS)  = (uint32_t)(uintptr_t)data | BUS_MEMORY;
    REG(c + SETTINGS) = settings | PIECE | 1u << 20 | SET_ON;
}

// Returns the number of bytes, or -1. The next piece then needs the other kind
static int transfer(uint32_t settings, uint32_t kind, volatile void *data,
                    uint32_t size)
{
    uint64_t begin = micros();
    start(0, settings, kind, data, size);
    while (micros() - begin < TIMEOUT) {
        uint32_t events = REG(CHANNEL(0) + EVENTS);
        if (events & EVENT_BAD) return -1;
        if (events & EVENT_DONE) {
            asm volatile("dsb sy");
            return size - (REG(CHANNEL(0) + SIZES) & SIZE_MASK);
        }
        if (events & EVENT_HALTED)          // the device was not ready
            start(0, settings, kind, data, size);
    }
    return -1;
}

// Request to the device itself. What it answers is in "in", at most one piece
static int request(int device, uint8_t type, uint8_t number, uint16_t value,
                   uint16_t index, uint16_t size)
{
    uint32_t to = (uint32_t)device << 22;
    const uint8_t s[8] = { type, number, value, value >> 8, index, index >> 8, size,
                           size >> 8 };
    for (int i = 0; i < 8; i++) setup[i] = s[i];
    if (transfer(to, KIND_SETUP, setup, 8) != 8) return -1;
    int n = size ? transfer(to | SET_IN, KIND_DATA1, in, size) : 0;
    if (n < 0) return -1;
    // The end is an empty packet in the other direction
    return transfer(size ? to : to | SET_IN, KIND_DATA1, out, 0) < 0 ? -1 : n;
}

static int wait_port(uint32_t bit)
{
    uint64_t begin = micros();
    while (!(REG(PORT) & bit))
        if (micros() - begin > TIMEOUT / 5) return 0;
    return 1;
}

static int hex(uint8_t c)
{
    return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
}

// The DNS server of QEMU does not work if the host also has some with IPv6. So "make
// run" writes the address of the real one into the serial number of the device
static void read_dns(int text)
{
    int size = text ? request(DEVICE, 0x80, 6, 3 << 8 | text, 0x0409, 32) : 0;
    uint32_t part = 0, n = 0, digits = 0;
    uint8_t ip[4];
    for (int i = 2; i <= size; i += 2) {
        uint8_t c = i < size ? in[i] : '.';
        if (c >= '0' && c <= '9') {
            part = part * 10 + c - '0';
            digits++;
        } else {
            if (c != '.' || n == 4 || !digits || part > 255) return;
            ip[n++] = part;
            part = digits = 0;
        }
    }
    if (n == 4) __builtin_memcpy(dns, ip, 4);
}

static void expect_piece(void)
{
    start(CHANNEL_RECEIVE, DEVICE << 22 | DATA_PIPE << 11 | SET_IN | SET_BULK,
          kind_receive, in + in_used, PIECE);
}

static int start_device(void)
{
    if (request(0, 0x80, 6, 1 << 8, 0, 18) != 18) return 0;     // what are you?
    if (in[8] != 0x25 || in[9] != 0x05 || in[10] != 0xA2 || in[11] != 0xA4) return 0;
    int serial_number = in[16];
    if (request(0, 0x00, 5, DEVICE, 0, 0) < 0) return 0;        // your address
    wait(2000);
    // Text: size, type, then 12 digits with 16 bits each
    if (request(DEVICE, 0x80, 6, 3 << 8 | MAC_TEXT, 0x0409, 26) != 26) return 0;
    for (int i = 0; i < 6; i++)
        mac[i] = hex(in[2 + 4 * i]) << 4 | hex(in[4 + 4 * i]);
    read_dns(serial_number);
    if (request(DEVICE, 0x00, 9, 1, 0, 0) < 0) return 0;        // CDC Ethernet
    return request(DEVICE, 0x01, 11, 1, 1, 0) >= 0;             // start it
}

int qemunet_open(uintptr_t address)
{
    uint32_t id;
    if (!probe_read(address + ID, &id) || (id & ID_MASK) != ID_DWC2) return 0;
    base = address;
    REG(RESET) = RESET_NOW;
    uint64_t begin = micros();
    while (REG(RESET) & RESET_NOW)
        if (micros() - begin > TIMEOUT / 5) return 0;
    REG(AHB_CONFIG)  = AHB_DMA;
    REG(HOST_CONFIG) = 1;                       // 48 MHz
    REG(PORT) = PORT_POWER;
    if (!wait_port(PORT_CONNECTED)) return 0;   // started without a network
    REG(PORT) = PORT_POWER | PORT_RESET;
    wait(50000);
    REG(PORT) = PORT_POWER;
    if (!wait_port(PORT_ENABLED)) return 0;
    REG(PORT) = PORT_POWER | PORT_CHANGES;
    wait(10000);
    found = start_device();
    if (found) expect_piece();
    return found;
}

int qemunet_send(const void *data, uint32_t size)
{
    if (size < 14 || size > NET_FRAME) return ERR_INVALID;
    const uint32_t settings = DEVICE << 22 | DATA_PIPE << 11 | SET_BULK;
    __builtin_memcpy(out, data, size);
    // A packet ends with a piece that is not full, it can be empty
    for (uint32_t at = 0; at <= size; at += PIECE) {
        uint32_t part = size - at < PIECE ? size - at : PIECE;
        if (transfer(settings, kind_send, out + at, part) < 0) return ERR_NETWORK;
        kind_send ^= KIND_DATA1;
    }
    sent++;
    return 0;
}

int qemunet_receive(void *data, uint32_t room)
{
    for (;;) {
        uint32_t events = REG(CHANNEL(CHANNEL_RECEIVE) + EVENTS);
        if (!(events & (EVENT_DONE | EVENT_HALTED | EVENT_BAD))) return 0;
        if (!(events & EVENT_DONE)) {           // nothing there yet
            expect_piece();
            return 0;
        }
        asm volatile("dsb sy");
        uint32_t part = PIECE - (REG(CHANNEL(CHANNEL_RECEIVE) + SIZES) & SIZE_MASK);
        kind_receive ^= KIND_DATA1;
        in_used += part;
        if (part == PIECE && in_used <= ROOM - PIECE) {
            expect_piece();
            continue;
        }
        uint32_t size = in_used < room ? in_used : room;
        __builtin_memcpy(data, in, size);
        in_used = 0;
        expect_piece();
        if (size) received++;
        return size;
    }
}

void qemunet_info(struct net_info *info)
{
    *info = (struct net_info){ .name = "USB (QEMU)", .mac_known = 1,
                               .full_duplex = 1, .state = NET_UP, .speed = 12,
                               .sent = sent, .received = received };
    __builtin_memcpy(info->mac, mac, 6);
    __builtin_memcpy(info->dns, dns, 4);
}
