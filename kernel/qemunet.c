// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemunet.c: the network adapter of "make run", a USB device
//
// It is called usb-net in QEMU and speaks CDC Ethernet, so packets go over the cable
// just as they are

#include "bdos.h"
#include "mmu.h"
#include "qemunet.h"
#include "qemuusb.h"

#define DATA_PIPE   2               // its number for packets, in both directions
#define MAC_TEXT    3               // the text with its address
#define CHANNEL_RECEIVE 1
#define ROOM        (24 * PIECE)    // for one packet, NET_FRAME is 1514

static int device = 0;                  // its address, 0 = not there
static uint8_t mac[6];
static uint8_t dns[4];                  // 0 = use the one from DHCP
static uint32_t sent, received;
static uint32_t in_used = 0;            // bytes of a packet that is arriving
static uint32_t kind_send = KIND_DATA0, kind_receive = KIND_DATA0;

static FOR_DEVICES(64) uint8_t out[ROOM];
static FOR_DEVICES(64) uint8_t in[ROOM];

static int hex(uint8_t c)
{
    return c <= '9' ? c - '0' : (c | 0x20) - 'a' + 10;
}

// The DNS server of QEMU does not work if the host also has some with IPv6. So "make
// run" writes the address of the real one into the serial number of the device
static void read_dns(int text)
{
    int size = text ? qemuusb_request(device, 0x80, 6, 3 << 8 | text, 0x0409, 32) : 0;
    uint32_t part = 0, n = 0, digits = 0;
    uint8_t ip[4];
    for (int i = 2; i <= size; i += 2) {
        uint8_t c = i < size ? qemuusb_answer[i] : '.';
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
    qemuusb_start(CHANNEL_RECEIVE, TO(device, DATA_PIPE) | SET_IN | SET_BULK,
                  kind_receive, in + in_used, PIECE);
}

void qemunet_open(int address, int serial_number)
{
    // Text: size, type, then 12 digits with 16 bits each
    if (qemuusb_request(address, 0x80, 6, 3 << 8 | MAC_TEXT, 0x0409, 26) != 26) return;
    for (int i = 0; i < 6; i++)
        mac[i] = hex(qemuusb_answer[2 + 4 * i]) << 4 | hex(qemuusb_answer[4 + 4 * i]);
    device = address;
    read_dns(serial_number);
    if (qemuusb_request(device, 0x00, 9, 1, 0, 0) < 0           // CDC Ethernet
        || qemuusb_request(device, 0x01, 11, 1, 1, 0) < 0) {    // start it
        device = 0;
        return;
    }
    expect_piece();
}

int qemunet_found(void)
{
    return device != 0;
}

int qemunet_send(const void *data, uint32_t size)
{
    if (size < 14 || size > NET_FRAME) return ERR_INVALID;
    const uint32_t settings = TO(device, DATA_PIPE) | SET_BULK;
    __builtin_memcpy(out, data, size);
    // A packet ends with a piece that is not full, it can be empty
    for (uint32_t at = 0; at <= size; at += PIECE) {
        uint32_t part = size - at < PIECE ? size - at : PIECE;
        if (qemuusb_transfer(settings, kind_send, out + at, part) < 0)
            return ERR_NETWORK;
        kind_send ^= KIND_DATA1;
    }
    sent++;
    return 0;
}

int qemunet_receive(void *data, uint32_t room)
{
    for (;;) {
        int part = qemuusb_result(CHANNEL_RECEIVE, PIECE);
        if (part == 0) return 0;
        if (part-- < 0) {                       // nothing there yet
            expect_piece();
            return 0;
        }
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
