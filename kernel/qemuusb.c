// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// qemuusb.c: the USB devices of "make run"
//
// The registers of the USB controller are as in Linux (drivers/usb/dwc2/hw.h). This
// is not a driver for real USB devices: it knows only those of QEMU, and leaves out
// what QEMU does not need. "make run" connects a hub, and to it the network adapter
// (see qemunet.c), a keyboard and a mouse

#include "bios.h"
#include "mmu.h"
#include "qemunet.h"
#include "qemuusb.h"
#include "timer.h"
#include "usb.h"
#include "usbkbd.h"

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
#define SET_INTERRUPT  (3u << 18)
#define SET_ON         (1u << 31)
#define EVENT_DONE     (1u << 0)
#define EVENT_HALTED   (1u << 1)
#define EVENT_BAD      (1u << 2 | 1u << 3 | 0x780)  // bus error, refused, broken
#define SIZE_MASK      0x7FFFF
#define KIND_SETUP     3u

#define BUS_MEMORY  0xC0000000u     // our memory, as the devices see it
#define TIMEOUT     1000000         // microseconds

static uintptr_t base = 0;
static int next_address = 1;        // for the next device

static FOR_DEVICES(64) uint8_t setup[8];
FOR_DEVICES(64) uint8_t qemuusb_answer[PIECE];

// Transfer one piece. QEMU does this at once, but waits after each one if there are
// several in a row
void qemuusb_start(int channel, uint32_t settings, uint32_t kind, volatile void *data,
                   uint32_t size)
{
    uintptr_t c = CHANNEL(channel);
    asm volatile("dsb sy");
    REG(c + EVENTS)   = 0xFFFFFFFF;
    REG(c + SIZES)    = kind << 29 | 1u << 19 | size;
    REG(c + ADDRESS)  = (uint32_t)(uintptr_t)data | BUS_MEMORY;
    REG(c + SETTINGS) = settings | PIECE | 1u << 20 | SET_ON;
}

int qemuusb_transfer(uint32_t settings, uint32_t kind, volatile void *data,
                     uint32_t size)
{
    uint64_t begin = micros();
    qemuusb_start(0, settings, kind, data, size);
    while (micros() - begin < TIMEOUT) {
        uint32_t events = REG(CHANNEL(0) + EVENTS);
        if (events & EVENT_BAD) return -1;
        if (events & EVENT_DONE) {
            asm volatile("dsb sy");
            return size - (REG(CHANNEL(0) + SIZES) & SIZE_MASK);
        }
        if (events & EVENT_HALTED)          // the device was not ready
            qemuusb_start(0, settings, kind, data, size);
    }
    return -1;
}

int qemuusb_request(int device, uint8_t type, uint8_t number, uint16_t value,
                    uint16_t index, uint16_t size)
{
    uint32_t to = TO(device, 0);
    const uint8_t s[8] = { type, number, value, value >> 8, index, index >> 8, size,
                           size >> 8 };
    for (int i = 0; i < 8; i++) setup[i] = s[i];
    if (qemuusb_transfer(to, KIND_SETUP, setup, 8) != 8) return -1;
    int n = size ? qemuusb_transfer(to | SET_IN, KIND_DATA1, qemuusb_answer, size) : 0;
    if (n < 0) return -1;
    // The end is an empty packet in the other direction
    return qemuusb_transfer(size ? to : to | SET_IN, KIND_DATA1, setup, 0) < 0
           ? -1 : n;
}

int qemuusb_result(int channel, uint32_t size)
{
    uint32_t events = REG(CHANNEL(channel) + EVENTS);
    if (events & EVENT_DONE) {
        asm volatile("dsb sy");
        return size - (REG(CHANNEL(channel) + SIZES) & SIZE_MASK) + 1;
    }
    return events & (EVENT_HALTED | EVENT_BAD) ? -1 : 0;
}

static int wait_port(uint32_t bit)
{
    uint64_t begin = micros();
    while (!(REG(PORT) & bit))
        if (micros() - begin > TIMEOUT / 5) return 0;
    return 1;
}

// ---- Keyboard and mouse ----

#define CHANNEL_KEYBOARD 2              // 1 belongs to the network
#define CHANNEL_MOUSE    3
#define REPORT_SIZE      8
#define PAUSE            2000           // microseconds between two questions

static struct input {
    int      device;                    // its address, 0 = none
    uint32_t kind;
} inputs[2];                            // keyboard, mouse
static FOR_DEVICES(64) uint8_t reports[2][64];

static void expect(int i)
{
    qemuusb_start(CHANNEL_KEYBOARD + i, TO(inputs[i].device, 1) | SET_IN | SET_INTERRUPT,
                  inputs[i].kind, reports[i], REPORT_SIZE);
}

void qemuusb_poll(void)
{
    static uint64_t last = 0;
    if (!inputs[0].device && !inputs[1].device) return;
    if (micros() - last < PAUSE) return;
    last = micros();
    for (int i = 0; i < 2; i++) {
        if (!inputs[i].device) continue;
        int n = qemuusb_result(CHANNEL_KEYBOARD + i, REPORT_SIZE);
        if (n == 0) continue;
        const uint8_t *r = reports[i];
        if (n > 0) inputs[i].kind ^= KIND_DATA1;
        if (n == REPORT_SIZE + 1 && i == 0) keyboard_report(r);
        // Buttons, x, y, wheel
        if (n >= 4 + 1 && i == 1)
            mouse_moved((int8_t)r[1], (int8_t)r[2], (int8_t)r[3], r[0] & 7);
        expect(i);
    }
}

// ---- Finding the devices ----

#define PORT_POWERED 8                  // properties of a port of the hub
#define PORT_RESTART 4
#define CLASS_HUB    9

// The device that was just reset, it answers at address 0
static void start_device(void);

static void start_hub(int hub)
{
    if (qemuusb_request(hub, 0xA0, 6, 0x29 << 8, 0, 8) < 3) return;
    int ports = qemuusb_answer[2];
    for (int p = 1; p <= ports; p++) {
        qemuusb_request(hub, 0x23, 3, PORT_POWERED, p, 0);
        if (qemuusb_request(hub, 0xA3, 0, 0, p, 4) != 4) continue;
        if (!(qemuusb_answer[0] & 1)) continue;             // nothing connected
        if (qemuusb_request(hub, 0x23, 3, PORT_RESTART, p, 0) < 0) continue;
        wait(10000);
        start_device();
    }
}

static void start_device(void)
{
    const uint8_t *a = qemuusb_answer;
    if (qemuusb_request(0, 0x80, 6, 1 << 8, 0, 18) != 18) return;   // what are you?
    int class = a[4], serial_number = a[16];
    int network = a[8] == 0x25 && a[9] == 0x05 && a[10] == 0xA2 && a[11] == 0xA4;
    int device = next_address++;
    if (qemuusb_request(0, 0x00, 5, device, 0, 0) < 0) return;      // your address
    wait(2000);
    if (network) {
        qemunet_open(device, serial_number);
        return;
    }
    // The configuration, 9 bytes, and then the first interface
    if (qemuusb_request(device, 0x80, 6, 2 << 8, 0, PIECE) < 18) return;
    int input = a[9 + 5] == 3 && a[9 + 6] == 1 ? a[9 + 7] : 0;
    if (qemuusb_request(device, 0x00, 9, a[5], 0, 0) < 0) return;
    if (class == CLASS_HUB) {
        start_hub(device);
    } else if (input == 1 || input == 2) {
        inputs[input - 1] = (struct input){ device, KIND_DATA0 };
        if (input == 1) keyboard_present();
        if (input == 2) mouse_present(1);
        expect(input - 1);
    }
}

// ---- Start ----

int qemuusb_open(uintptr_t address)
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
    if (!wait_port(PORT_CONNECTED)) return 0;   // started without devices
    REG(PORT) = PORT_POWER | PORT_RESET;
    wait(50000);
    REG(PORT) = PORT_POWER;
    if (!wait_port(PORT_ENABLED)) return 0;
    REG(PORT) = PORT_POWER | PORT_CHANGES;
    wait(10000);
    start_device();
    return 1;
}
