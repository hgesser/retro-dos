// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios_pi5.c: Raspberry Pi 5 and 500 (Broadcom BCM2712)
//
// Many things can go wrong on a new model that no emulator knows, so every step
// is a message, and they appear on the serial ports at once

#include "bdos.h"
#include "bios.h"
#include "bios_common.h"
#include "console.h"
#include "core.h"
#include "gem.h"
#include "log.h"
#include "mailbox.h"
#include "mmu.h"
#include "pcie.h"
#include "rng.h"
#include "rp1.h"
#include "sd.h"
#include "serial.h"
#include "timer.h"
#include "usb.h"
#include "wlan.h"
#include "xhci.h"

// The devices in the processor itself are above 64 GB
#define DEVICES_START 0x1000000000UL
#define DEVICES_END   0x1080000000UL

#define MBOX_BASE     0x107C013880UL
#define MBOX_MEMORY   0xC0000000u   // our memory without the cache of the
                                    // graphics processor

// Serial port at the small connector between the HDMI sockets of the Pi 5
#define DEBUG_UART    0x107D001000UL
#define DEBUG_CLOCK   44000000      // if the firmware does not tell it

#define RNG_BASE      0x107D208000UL     // random numbers, see rng.h

// The green LED is connected to pin 9 of this GPIO controller, 0 = on
#define GPIO_AON      0x107D517C00UL
#define GPIO_DATA     (*(volatile uint32_t *)(GPIO_AON + 0x04))
#define GPIO_INPUT    (*(volatile uint32_t *)(GPIO_AON + 0x08))
#define LED           (1u << 9)

#define TYPE_500      0x19          // in the revision of the board
static uint32_t    board_type;
static uintptr_t   rp1;             // address of the RP1, 0 = not found
static const char *rp1_state;
static int         memory_open;     // the RP1 can reach our memory
static int         header_uart;     // the port at the 40-pin header works

// ---- LED ----

static void led(int on)
{
    GPIO_INPUT &= ~LED;
    GPIO_DATA = on ? GPIO_DATA & ~LED : GPIO_DATA | LED;
}

// A sign of life that does not need a cable
static void led_blink(void)
{
    for (int i = 0; i < 3; i++) {
        led(0);
        wait(150000);
        led(1);
        wait(150000);
    }
}

// ---- Serial ports ----

static int uart_running(uintptr_t base)
{
    uint32_t control;
    return probe_read(base + 0x30, &control) && control != 0xFFFFFFFF
           && control & 1 && UART_IBRD(base) != 0;
}

// Send something. If it never gets out, the port has no clock, and we would
// wait for it forever later on
static int uart_sends(uintptr_t base)
{
    UART_DR(base) = '\r';
    uint64_t start = micros();
    while (UART_FR(base) & UART_FR_BUSY)
        if (micros() - start > 50000) return 0;
    return 1;
}

// If the firmware is already using the port, its baud rate is right
static void debug_uart_init(void)
{
    if (uart_running(DEBUG_UART)) {
        UART_CR(DEBUG_UART) = UART_CR_ON;
    } else {
        uint32_t clock = mbox_tag(TAG_CLOCK_RATE, CLOCK_UART, 0);
        serial_setup(DEBUG_UART, clock ? clock : DEBUG_CLOCK);
    }
    if (uart_sends(DEBUG_UART)) serial_add(DEBUG_UART);
}

// GPIO 14 (transmit) and 15 (receive) at the 40-pin header, as on the Pi 4. This
// port is in the RP1. With enable_rp1_uart=1 in config.txt the firmware
// switches it on
static void header_uart_init(void)
{
    static const uintptr_t places[] = { RP1_FIRMWARE, RP1_LINUX };
    for (int i = 0; i < 2 && !rp1; i++)
        if (uart_running(places[i] + RP1_UART0)) rp1 = places[i];
    if (!rp1) {
        rp1 = rp1_find(&rp1_state);
        if (rp1 && !uart_running(rp1 + RP1_UART0)) return;
    }
    if (!rp1) return;
    uintptr_t uart = rp1 + RP1_UART0;

    // Function 4 of both pins is this port. The firmware only needs to send, so
    // also make sure that we can receive
    for (int pin = 14; pin <= 15; pin++) {
        volatile uint32_t *function =
            (volatile uint32_t *)(rp1 + RP1_GPIO + 8 * pin + 4);
        volatile uint32_t *pad =
            (volatile uint32_t *)(rp1 + RP1_PADS + 4 * pin + 4);
        // Bits 2-3: pull resistor, 2 = up. Bit 6: input on, bit 7: output off
        if (pin == 14) *pad = *pad & ~(3u << 2 | 1u << 7);
        else           *pad = (*pad & ~(3u << 2)) | 2u << 2 | 1u << 6;
        // Bits 0-4: function, 12-17: 0 = the port decides about the pin
        *function = (*function & ~(0x1Fu | 0x3Fu << 12)) | 4;
    }
    UART_CR(uart) = UART_CR_ON;
    if (uart_sends(uart)) {
        serial_add(uart);
        header_uart = 1;
    }
}

// ---- Reports ----

static void print_address(uint64_t a)
{
    print_hex(a >> 32);
    print_hex((uint32_t)a);
}

static void print_uart(uintptr_t base)
{
    print("divisor ");    print_decimal(UART_IBRD(base));
    print(" + ");         print_decimal(UART_FBRD(base));
    print("/64");
}

static void print_model(void)
{
    mbox_tag(TAG_BOARD_REVISION, 0, 0);
    if (mbox[1] != 0x80000000) {
        log_text(LOG_CRIT, "system", "no answer from the mailbox of the firmware");
        return;
    }
    uint32_t revision = mbox[5], type = revision >> 4 & 0xFF;
    board_type = type;
    log_start(LOG_NOTICE, "system");
    print("Raspberry Pi ");
    print(type == 0x17 ? "5" : type == TYPE_500 ? "500" :
          type == 0x18 || type == 0x1A ? "Compute Module 5" : "(unknown)");
    print(", revision ");  print_hex(revision);
    log_end();
}

// ---- Screen ----

static struct framebuffer screen;       // address = 0: none

// Ask for a framebuffer. The firmware decides about size and depth itself, so
// use what it answers
static int screen_request(uint32_t width, uint32_t height, uint32_t bits)
{
    const uint32_t message[] = {
        0, 0,
        TAG_SET_SCREEN,  8, 0, width, height,   // answer in 5 and 6
        TAG_SET_BUFFER,  8, 0, width, height,   // 10 and 11
        TAG_SET_DEPTH,   4, 0, bits,            // 15
        TAG_SET_ORDER,   4, 0, 0,               // 19
        TAG_SET_OFFSET,  8, 0, 0, 0,            // 23 and 24
        TAG_FRAMEBUFFER, 8, 0, 4096, 0,         // 28 and 29
        TAG_PITCH,       4, 0, 0,               // 33
        0
    };
    _Static_assert(sizeof message <= sizeof mbox, "message too long");
    for (unsigned i = 0; i < sizeof message / 4; i++) mbox[i] = message[i];
    mbox[0] = sizeof message;
    int ok = mbox_call();

    log_start(LOG_NOTICE, "screen");
    print("asked for ");          print_decimal(width);
    print(" x ");                 print_decimal(height);
    print(" x ");                 print_decimal(bits);
    print(", got ");              print_decimal(mbox[5]);
    print(" x ");                 print_decimal(mbox[6]);
    print(" (");                  print_decimal(mbox[10]);
    print(" x ");                 print_decimal(mbox[11]);
    print(") x ");                print_decimal(mbox[15]);
    log_end();
    log_start(LOG_NOTICE, "screen");
    print("order ");              print_decimal(mbox[19]);
    print(", address ");          print_hex(mbox[28]);
    print(", size ");             print_hex(mbox[29]);
    print(", pitch ");            print_decimal(mbox[33]);
    if (!ok) print(", failed");
    log_end();
    if (!ok) return 0;

    struct framebuffer f = {
        .address = mbox[28] & 0x3FFFFFFF,
        .width   = mbox[5] < mbox[10] ? mbox[5] : mbox[10],
        .height  = mbox[6] < mbox[11] ? mbox[6] : mbox[11],
        .bits    = mbox[15],
        .swapped = mbox[19] == 1,
        .pitch   = mbox[33],
        .opaque  = 0xFF000000
    };
    // The Pi 500 answers "32 bits" to every request for them, but its lines are
    // only long enough for 16. So compare that, too. And the framebuffer must be
    // behind the RAM disk and below 1 GB
    uint64_t end = f.address + (uint64_t)f.pitch * f.height;
    if (f.address < RAMDISK_BASE + RAMDISK_SIZE || end > 0x40000000) return 0;
    if (f.width < 640 || f.height < 480 || (f.bits != 16 && f.bits != 32)
        || f.pitch < f.width * (f.bits / 8)) return 0;
    screen = f;
    return 1;
}

static void screen_init(void)
{
    mbox_tag(TAG_DISPLAYS, 0, 0);
    log_start(LOG_NOTICE, "screen");
    print("monitors ");           print_decimal(mbox[5]);
    mbox_tag(TAG_SCREEN_SIZE, 0, 0);
    uint32_t width = mbox[5], height = mbox[6];
    print(", size ");             print_decimal(width);
    print(" x ");                 print_decimal(height);
    log_end();
    if (width < 640 || height < 480 || width > 7680 || height > 4320) {
        width  = 640;
        height = 480;
    }
    if (!screen_request(width, height, 32) && !screen_request(width, height, 16)) {
        log_text(LOG_CRIT, "screen", "not usable");
        return;
    }
    mbox_tag(TAG_SET_ALPHA, 2, 0);
    log_start(LOG_NOTICE, "screen");
    print("alpha mode ");         print_decimal(mbox[5]);
    log_end();
}

// ---- SD card ----

// The same kind of controller as in the Pi 4. Next to it are registers for the
// pins. Addresses, pins and order of the steps are those of Linux
// (sdhci-brcmstb.c, bcm2712-rpi-5-b.dts)
#define SDIO1_BASE    0x1000FFF000UL
#define SDIO1_CLOCK   200000000
#define SDIO1_REG(r)  (*(volatile uint32_t *)(SDIO1_BASE + (r)))
#define SDIO1_PINS    0x1000FFF400UL
#define PINS_CONTROL  (*(volatile uint32_t *)(SDIO1_PINS + 0x000))
#define PINS_SELECT   (*(volatile uint32_t *)(SDIO1_PINS + 0x044))
#define PINS_50MHZ    (*(volatile uint32_t *)(SDIO1_PINS + 0x1AC))

// Pins of the GPIO controller that also has the LED
#define SD_1V8        (1u << 3)     // 1 = signals with 1.8 volts, 0 = 3.3
#define SD_POWER      (1u << 4)     // 1 = the card has power
#define SD_MISSING    (1u << 5)     // 0 = a card is inserted

// Functions of these pins, 4 bits each, 0 = GPIO. Pin 0 starts at bit 0
#define PIN_FUNCTIONS (*(volatile uint32_t *)0x107D51070CUL)

// Pull resistors of the lines to the card, 2 bits each, 2 = up. They are here in
// the D0 version of the chip, which every Pi 500 has. The Pi 5 has existed with
// an older one, too, so there rely on the firmware
#define PULLS_D0      (*(volatile uint32_t *)0x107D504118UL)
#define PULL(n, v)    ((uint32_t)(v) << 2 * (n))
#define PULLS(v)      (PULL(3, v) | PULL(6, v) | PULL(7, v) | PULL(8, v) \
                       | PULL(9, v))        // command, data 0 to 3

static void pi5_sd_power(int on)
{
    // First the level, then make it an output, then take the pin away from
    // whatever the firmware has used it for
    GPIO_DATA = (GPIO_DATA & ~(SD_1V8 | SD_POWER)) | (on ? SD_POWER : 0);
    GPIO_INPUT &= ~(SD_1V8 | SD_POWER);
    PIN_FUNCTIONS &= ~0x000FF000u;
}

static int pi5_sd_find(void)
{
    return sd_init(SDIO1_BASE, SDIO1_CLOCK);
}

static const struct sd_slot pi5_sd = { pi5_sd_find, pi5_sd_power };

static void sd_report(void)
{
    log_start(LOG_NOTICE, "sd");
    print("state ");                 print_hex(SDIO1_REG(0x24));
    print(", power ");               print_hex(SDIO1_REG(0x28));
    print(", clock ");               print_hex(SDIO1_REG(0x2C));
    print(", mode ");                print_hex(SDIO1_REG(0x3C));
    log_end();
    log_start(LOG_NOTICE, "sd");
    print("control ");               print_hex(PINS_CONTROL);
    print(", select ");              print_hex(PINS_SELECT);
    print(", 50 MHz ");              print_hex(PINS_50MHZ);
    log_end();
    log_start(LOG_NOTICE, "sd");
    print("GPIO ");                  print_hex(GPIO_DATA);
    print(", inputs ");              print_hex(GPIO_INPUT);
    print(", functions ");           print_hex(PIN_FUNCTIONS);
    print(", pulls ");               print_hex(PULLS_D0);
    log_end();
}

// Read the start of a medium twice. Both times it has to be the same. Continues a
// message
static int medium_test(int dev)
{
    static uint8_t block[512];
    uint32_t sums[2];
    uint64_t start = micros();
    for (int i = 0; i < 2; i++) {
        uint32_t sum = 0;
        for (uint32_t n = 0; n < 256; n++) {
            if (common_read_blocks(dev, n, 1, block) != 0) {
                log_raise(LOG_WARN);
                print("cannot read block ");  print_decimal(n);
                return -1;
            }
            for (int j = 0; j < 512; j++) sum = sum * 31 + block[j];
        }
        sums[i] = sum;
    }
    uint32_t us = micros() - start;
    print("read 2 x 128 KB in ");  print_decimal(us / 1000);
    if (sums[0] != sums[1]) log_raise(LOG_CRIT);
    print(sums[0] == sums[1] ? " ms, both the same"
                             : " ms, but they are DIFFERENT");
    return 0;
}

static void pi5_sd_init(void)
{
    uint32_t version;
    if (!probe_read(SDIO1_BASE + 0xFC, &version)) {
        log_text(LOG_WARN, "sd", "cannot access the controller");
        return;
    }
    log_start(LOG_NOTICE, "sd");
    print("controller version ");      print_hex(version);
    print(", capabilities ");          print_hex(SDIO1_REG(0x40));
    print(" ");                        print_hex(SDIO1_REG(0x44));
    log_end();
    log_text(LOG_NOTICE, "sd", GPIO_DATA & SD_MISSING ? "slot is empty"
                                                      : "card inserted");

    // The firmware may have used the card with 1.8 volts. Only turning it off
    // brings it back to 3.3 volts. Stop the clock before that
    SDIO1_REG(0x2C) = 0;
    pi5_sd_power(0);
    wait(100000);
    pi5_sd_power(1);
    wait(10000);
    if (board_type == TYPE_500) PULLS_D0 = (PULLS_D0 & ~PULLS(3)) | PULLS(2);

    // Always claim that there is a card. We ask it ourselves, as on the Pi 4
    PINS_CONTROL = (PINS_CONTROL & ~(1u << 30)) | 1u << 31;
    PINS_SELECT  = (PINS_SELECT & ~3u) | 2;             // SD, not eMMC
    PINS_50MHZ   = (PINS_50MHZ & ~1u) | 1u << 31;       // as Linux does

    int r = common_sd_find(&pi5_sd);
    if (r == SD_OK) {
        log_start(LOG_NOTICE, "sd");
        int failed = medium_test(DEV_SD);
        log_end();
        if (failed) common_sd_error(LOG_WARN);
        return;
    }
    int level = r == SD_NO_CARD ? LOG_NOTICE : LOG_WARN;
    log_text(level, "sd", r == SD_NO_CARD ? "no card found" : "the card has failed");
    common_sd_error(level);
    sd_report();
}

// ---- USB ----

// The controllers can do more than hosts have to. This register says which role
// they play, bits 12-13: 1 = host
#define USB_ROLE      0xC110

static int usb_start(uint32_t n, uintptr_t base)
{
    volatile uint32_t *role = (volatile uint32_t *)(base + USB_ROLE);
    uint32_t structure = *(volatile uint32_t *)(base + 4);
    log_start(LOG_NOTICE, "usb");
    print("controller ");       print_decimal(n);
    print(": version ");        print_hex(*(volatile uint32_t *)base);
    print(", structure ");      print_hex(structure);
    print(" ");                 print_hex(*(volatile uint32_t *)(base + 8));
    print(", role ");           print_hex(*role);
    if ((*role >> 12 & 3) != 1) *role = (*role & ~(3u << 12)) | 1u << 12;

    log_end();
    log_start(LOG_NOTICE, "usb");
    print("controller ");       print_decimal(n);
    if (xhci_init(base, RP1_MEMORY) != 0) {
        print(": does not start, status ");
    } else if (xhci_test() != 0) {
        print(": cannot use the memory, status ");
    } else {
        print(": running");
        log_end();
        return 1;
    }
    log_raise(LOG_WARN);
    print_hex(xhci_status(base));
    log_end();
    return 0;
}

static void pi5_usb_init(void)
{
    if (!rp1) return;
    const uintptr_t places[] = { rp1 + RP1_USB0, rp1 + RP1_USB1 };
    int running = 0;
    for (int i = 0; i < 2; i++) {
        uint32_t v;
        if (!probe_read(places[i], &v) || (v & 0xFF) < 0x20
            || v == 0xFFFFFFFF) {
            log_start(LOG_WARN, "usb");
            print("controller ");  print_decimal(i);
            print(": not there");
            log_end();
            return;
        }
        // The firmware may have used it. It must no longer access the memory
        // while we change the way there
        if (xhci_stop(places[i]) != 0) {
            log_start(LOG_WARN, "usb");
            print("controller ");  print_decimal(i);
            print(": does not stop");
            log_end();
            return;
        }
    }
    rp1_open_memory(rp1);
    memory_open = 1;
    pci_list(rp1_read_config);
    for (int i = 0; i < 2; i++) running += usb_start(i, places[i]);
    if (!running) return;

    usb_scan();
    log_start(LOG_NOTICE, "usb");
    print("ports:");
    for (int port = 1; port <= xhci_ports(); port++) {
        print(" ");
        print_hex(xhci_port_state(port));
    }
    log_end();

    for (int i = 0; i < USB_DISKS; i++) {
        uint32_t device;
        if (!usbdisk_medium(i)) continue;
        int slot = usbdisk_where(i, &device);
        log_start(LOG_NOTICE, "usb");
        print("medium in device ");    print_decimal(device);
        if (slot) {
            print(", slot ");          print_decimal(slot);
        }
        print(": ");
        medium_test(DEV_USB + i);
        log_end();
    }
}

// ---- Network ----

// Clocks for the network, control and divider. Names and values as in Linux
// (clk-rp1.c, rp1.dtsi)
#define CLOCK_ETH      0x064        // 125 MHz for sending
#define CLOCK_ETH_TIME 0x134        // 50 MHz for time stamps

// Pin 32 resets the PHY while it is low. It is the fifth one of its group
#define PHY_RESET      32
#define PHY_RESET_CTRL (RP1_GPIO + 0x4000 + 8 * (PHY_RESET - 28) + 4)
#define PHY_RESET_PAD  (RP1_PADS + 0x4004 + 4 * (PHY_RESET - 28))
#define PHY_RESET_OUT  (RP1_GPIO_OUT + 0x4000)
#define PHY_RESET_BIT  (1u << (PHY_RESET - 28))
#define OUT_ENABLE     0x0004
#define OUT_SET        0x2000       // here a 1 sets the bit,
#define OUT_CLEAR      0x3000       // and here it clears it
#define PHY_ADDRESS    1

static uint64_t net_memory;         // for packets
static int     net_found;           // there is a controller
static uint8_t net_mac[6];
static int     net_mac_known;

static volatile uint32_t *rp1_reg(uint32_t offset)
{
    return (volatile uint32_t *)(rp1 + offset);
}

// Hold the network still before the way to our memory changes
static void pi5_net_stop(void)
{
    if (rp1) net_found = gem_open(rp1 + RP1_ETH);
}

// Ask the firmware, otherwise see what it has left in the controller
static void find_mac(void)
{
    uint8_t left[6];
    int usable = gem_get_mac(left);
    log_start(LOG_NOTICE, "network");
    print("address left in the controller ");
    common_print_mac(left);
    log_end();
    net_mac_known = common_find_mac(net_mac);
    if (!net_mac_known && usable) {
        for (int i = 0; i < 6; i++) net_mac[i] = left[i];
        net_mac_known = 1;
    }
    if (net_mac_known) gem_set_mac(net_mac);
}

static void phy_reset(void)
{
    log_start(LOG_NOTICE, "network");
    print("reset pin, function ");           print_hex(*rp1_reg(PHY_RESET_CTRL));
    print(", pad ");                         print_hex(*rp1_reg(PHY_RESET_PAD));
    log_end();
    // First the level, then make it an output, then take over the pin.
    // Function 5 = we decide. Bits 12-17: 0 = no exceptions
    *rp1_reg(PHY_RESET_OUT + OUT_CLEAR) = PHY_RESET_BIT;
    *rp1_reg(PHY_RESET_OUT + OUT_SET + OUT_ENABLE) = PHY_RESET_BIT;
    *rp1_reg(PHY_RESET_PAD) &= ~(1u << 7);              // output on
    *rp1_reg(PHY_RESET_CTRL) =
        (*rp1_reg(PHY_RESET_CTRL) & ~(0x1Fu | 0x3Fu << 12)) | 5;
    (void)*rp1_reg(PHY_RESET_CTRL);
    wait(5000);
    *rp1_reg(PHY_RESET_OUT + OUT_SET) = PHY_RESET_BIT;
    (void)*rp1_reg(PHY_RESET_CTRL);
    wait(10000);
}

static void pi5_net_init(void)
{
    if (!net_found) {
        log_text(LOG_WARN, "network", "no controller found");
        return;
    }
    gem_report();
    log_start(LOG_NOTICE, "network");
    print("clocks ");
    print_hex(*rp1_reg(RP1_CLOCKS + CLOCK_ETH));           print(" ");
    print_hex(*rp1_reg(RP1_CLOCKS + CLOCK_ETH + 4));       print(", ");
    print_hex(*rp1_reg(RP1_CLOCKS + CLOCK_ETH_TIME));      print(" ");
    print_hex(*rp1_reg(RP1_CLOCKS + CLOCK_ETH_TIME + 4));
    log_end();
    find_mac();
    phy_reset();
    if (gem_start(PHY_ADDRESS) != 0) {
        log_text(LOG_WARN, "network", "the PHY does not answer");
        return;
    }
    struct net_info info;
    gem_info(&info);
    log_start(LOG_NOTICE, "network");
    print("PHY ");            print_hex(info.phy_id);
    print(" at address ");    print_decimal(info.phy_address);
    log_end();
    if (memory_open) gem_use_memory(net_memory, RP1_MEMORY);
}

static int pi5_net_device(uint32_t n, struct net_info *info)
{
    if (n > 0 || !net_found) return -1;
    *info = (struct net_info){ .name = "Cadence GEM",
                               .mac_known = net_mac_known };
    for (int i = 0; i < 6; i++) info->mac[i] = net_mac[i];
    gem_info(info);
    return 0;
}

static int pi5_net_send(uint32_t n, const void *data, uint32_t size)
{
    return n > 0 || !net_found ? ERR_NOT_FOUND : gem_send(data, size);
}

static int pi5_net_receive(uint32_t n, void *data, uint32_t room)
{
    return n > 0 || !net_found ? ERR_NOT_FOUND : gem_receive(data, room);
}

// ---- WLAN ----

#define SDIO2_BASE    0x1001100000UL
#define SDIO2_CONTROL (*(volatile uint32_t *)(SDIO2_BASE + 0x400))
#define SDIO2_CLOCK   200000000

// Pin 28 turns the chip on, 30 to 35 are clock, command and data 0 to 3. They belong
// to another GPIO controller than the SD card
#define GPIO2         0x107D508500UL
#define GPIO2_DATA    (*(volatile uint32_t *)(GPIO2 + 0x04))
#define GPIO2_INPUT   (*(volatile uint32_t *)(GPIO2 + 0x08))
#define WLAN_POWER    (1u << 28)

// Functions and pull resistors of its pins. Where they are and what they mean
// depends on the version of the chip, D0 has less pins
#define PINS2         0x107D504100UL
#define CHIP_VERSION  0x1001504004UL    // 2712 in the upper half, 30 = D0

static void pin2_set(uint32_t reg, uint32_t shift, uint32_t mask, uint32_t value)
{
    volatile uint32_t *r = (volatile uint32_t *)(PINS2 + 4 * reg);
    *r = (*r & ~(mask << shift)) | value << shift;
}

// function: 0 = GPIO. pull: 0 = none, 2 = up
static void pin2_use(int d0, uint32_t pin, uint32_t function, uint32_t pull)
{
    uint32_t at = d0 ? pin - 8 : pin;               // 8 functions per register
    pin2_set(at / 8, 4 * (at % 8), 15, function);
    at = d0 ? pin + 57 : pin + 112;                 // 15 resistors per register
    pin2_set(at / 15, 2 * (at % 15), 3, pull);
}

static void pi5_wlan_power(int on)
{
    GPIO2_DATA = on ? GPIO2_DATA | WLAN_POWER : GPIO2_DATA & ~WLAN_POWER;
}

static void pi5_wlan_init(void)
{
    uint32_t version, v;
    if (!probe_read(SDIO2_BASE + 0xFC, &v) || !probe_read(CHIP_VERSION, &version) ||
        !probe_read(GPIO2 + 0x04, &v) || !probe_read(PINS2, &v)) {
        log_text(LOG_NOTICE, "wlan", "cannot access the controller");
        return;
    }
    log_start(LOG_NOTICE, "wlan");
    print("processor version ");  print_hex(version);
    log_end();
    if (version >> 16 != 0x2712) return;            // then the pins are unknown, too
    int d0 = (version & 0xFF) >= 0x30;

    // First the level, then make it an output, as with the SD card
    pi5_wlan_power(0);
    GPIO2_INPUT &= ~WLAN_POWER;
    pin2_use(d0, 28, 0, 0);
    pin2_use(d0, 30, d0 ? 1 : 4, 0);
    pin2_use(d0, 31, d0 ? 1 : 4, 2);
    pin2_use(d0, 32, d0 ? 1 : 4, 2);
    pin2_use(d0, 33, d0 ? 1 : 3, 2);
    pin2_use(d0, 34, d0 ? 1 : 4, 2);
    pin2_use(d0, 35, d0 ? 1 : 3, 2);
    SDIO2_CONTROL = (SDIO2_CONTROL & ~(1u << 30)) | 1u << 31;   // there is a device

    static const struct wlan_slot slot = { SDIO2_BASE, SDIO2_CLOCK, pi5_wlan_power };
    wlan_open(&slot);
}

// ---- Start ----

static void memory_init(void)
{
    // Do not give the framebuffer to programs, wherever it is
    uint64_t memory_end = common_memory_end(screen.address ? screen.address
                                                           : 0x40000000);
    // The part behind the new end is mapped without cache below
    memory_end = net_memory = common_reserve(GEM_MEMORY);
    log_start(LOG_NOTICE, "memory");
    print_decimal(memory_end >> 20);
    print(" MB");
    log_end();

    mmu_map(MEMORY_START, memory_end, MMU_MEMORY);
    if (memory_end < 0x40000000)
        mmu_map(memory_end, 0x40000000, MMU_SCREEN);
    mmu_map(DEVICES_START, DEVICES_END, MMU_DEVICE);
    if (rp1) {
        uint64_t start = rp1 & ~0x3FFFFFFFUL;
        mmu_map(start, start + 0x40000000, MMU_DEVICE);
    }
    log_start(LOG_NOTICE, "memory");
    print("turning on the MMU and the cache ... ");
    mmu_start(1);
    print("done");
    log_end();
}

// The firmware has the standard interface PSCI for this. Cores have their numbers in bits
// 8 to 15 here
#define PSCI_CPU_ON 0xC4000003UL

static int pi5_start_core(unsigned n)
{
    return firmware_call(PSCI_CPU_ON, n << 8, (uint64_t)core_entry, 0);
}

static void pi5_init(void)
{
    console_init();                     // the screen follows later
    mbox_init(MBOX_BASE, MBOX_MEMORY);

    // The port at the header first, because the Pi 500 has no other one. Every
    // message appears before the step that could go wrong
    header_uart_init();
    print("\r\nRetro-DOS is starting.\r\n");
    led_blink();
    log_start(LOG_NOTICE, "serial");
    print("debug port ... ");
    debug_uart_init();
    print_uart(DEBUG_UART);
    log_end();

    // Without the RP1 there is neither USB nor a network
    log_start(rp1 ? LOG_NOTICE : LOG_CRIT, "pci");
    print("RP1: ");
    if (rp1) print_address(rp1);
    else     print(rp1_state);
    log_end();
    log_start(LOG_NOTICE, "serial");
    print("port at GPIO 14/15: ");
    if (header_uart) print_uart(rp1 + RP1_UART0);
    else             print("not available, needs enable_rp1_uart=1");
    log_end();
    if (rp1) rp1_report();
    print_model();
    screen_init();
    memory_init();
    if (screen.address) {
        log_start(LOG_NOTICE, "screen");
        print("drawing ... ");
        int done = console_attach(&screen);
        if (!done) log_raise(LOG_CRIT);
        print(done ? "done" : "failed");
        log_end();
    }
}

static void pi5_find_devices(void)
{
    common_full_speed();
    common_print_speed();
    pi5_sd_init();
    pi5_net_stop();
    rng_open(RNG_BASE);
    pi5_usb_init();
    pi5_net_init();
    pi5_wlan_init();
}

static void pi5_poll_devices(void)
{
    common_sd_poll(&pi5_sd);
    usb_poll();
    gem_poll();
}

static uint32_t pi5_medium(int dev)
{
    if (dev == DEV_RAMDISK) return 1;
    return dev == DEV_SD ? common_sd_medium() : usbdisk_medium(dev - DEV_USB);
}

static int pi5_pci_device(uint32_t n, struct pci_info *info)
{
    return rp1 ? pci_device(rp1_read_config, n, info) : -1;
}

const struct bios bios_pi5 = {
    .conout = common_conout,
    .conin  = common_conin,
    .conready = common_conready,
    .init   = pi5_init,
    .find_devices = pi5_find_devices,
    .poll_devices = pi5_poll_devices,
    .medium = pi5_medium,
    .pci_device = pi5_pci_device,
    .usb_device = usb_device_info,
    .net_device = pi5_net_device,
    .net_send = pi5_net_send,
    .net_receive = pi5_net_receive,
    .free_memory = common_free_memory,
    .read_blocks = common_read_blocks,
    .write_blocks = common_write_blocks,
    .column = console_column,
    .graphics = console_graphics,
    .draw = console_draw,
    .draw_picture = console_draw_picture,
    .screen_size = console_size,
    .mouse = mouse_read,
    .read_text = console_read,
    .symbol = common_symbol,
    .set_glyphs = console_set_glyphs,
    .get_glyphs = console_get_glyphs,
    .start_core = pi5_start_core
};
