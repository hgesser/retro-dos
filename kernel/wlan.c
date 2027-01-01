// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later AND ISC
// wlan.c: WLAN chip, see wlan.h
//
// How to talk to the chip comes from the driver bwfm of OpenBSD
// (sys/dev/sdmmc/if_bwfm_sdio.c, sys/dev/ic/bwfm.c and bwfmreg.h), which has this
// license:
//
//   Copyright (c) 2010-2016 Broadcom Corporation
//   Copyright (c) 2016,2017 Patrick Wildt <patrick@blueri.se>
//
//   Permission to use, copy, modify, and/or distribute this software for any
//   purpose with or without fee is hereby granted, provided that the above
//   copyright notice and this permission notice appear in all copies.
//
//   THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
//   WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
//   MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
//   ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
//   WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
//   ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
//   OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

#include "wlan.h"
#include "bdos.h"
#include "bios.h"
#include "devicetree.h"
#include "file.h"
#include "log.h"
#include "net.h"
#include "sdio.h"
#include "timer.h"
#include "wlanconf.h"
#include "wpa.h"

// The chip has a bus of its own with 32-bit addresses. Function 1 shows 32 KB of it,
// these registers select which
#define CHIP          1
#define WINDOW_LOW    0x1000A       // bit 15 of the address
#define WINDOW_MIDDLE 0x1000B       // bits 16 to 23
#define WINDOW_HIGH   0x1000C       // bits 24 to 31
#define WINDOW_SIZE   0x8000u
#define WINDOW_WORDS  0x8000u       // added to the address: access with 32 bits

#define CHIP_CLOCK    0x1000E
#define   FORCE_ALP     0x01        // ALP = the slow clock, enough for the registers
#define   REQUEST_ALP   0x08
#define   IGNORE_CHIP   0x20        // what the chip itself wants does not count
#define   HAVE_ALP      0x40
#define   HAVE_HT       0x80        // HT = the fast clock
#define   REQUEST_HT    0x10
#define   FORCE_HT      0x02
#define CHIP_PULLUPS  0x1000F
#define WATERMARK     0x10008
#define WAKE_UP       0x1001E
#define   WAIT_FOR_HT   0x02
#define SLEEP         0x1001F
#define   STAY_AWAKE    0x01

// The same in function 0
#define CARD_ABILITIES 0xF0
#define   KNOWS_CMD14    0x06
#define CARD_CONTROL   0xF1
#define   RESET_WLAN     0x02

// Addresses on the bus of the chip
#define COMMON        0x18000000u   // the core with general registers
#define   ABILITIES     0x04
#define   CORE_LIST     0xFC
#define   ABILITIES_2   0xAC
#define     POWER_CORE    (1u << 6) // the power management has a core of its own
#define   POWER_CONTROL 0x600       // from here on in that one or in COMMON
#define     POWER_RELOAD  (2u << 13)
#define   CONTROL_INDEX 0x650
#define   CONTROL_VALUE 0x654

static uint32_t window;             // start of the 32 KB, 1 = unknown
static const char *chip;            // its name, 0 = none there

static int select_window(uint32_t address)
{
    uint32_t start = address & ~(WINDOW_SIZE - 1);
    if (start == window) return 0;
    window = 1;
    if (sdio_write(CHIP, WINDOW_LOW,    start >> 8 & 0x80) != 0 ||
        sdio_write(CHIP, WINDOW_MIDDLE, start >> 16) != 0 ||
        sdio_write(CHIP, WINDOW_HIGH,   start >> 24) != 0) return -1;
    window = start;
    return 0;
}

static int chip_read(uint32_t address, uint32_t *value)
{
    uint8_t v[4];
    if (select_window(address) != 0) return -1;
    if (sdio_read_data(CHIP, (address & (WINDOW_SIZE - 1)) | WINDOW_WORDS, v, 4) != 0)
        return -1;
    *value = v[0] | v[1] << 8 | v[2] << 16 | (uint32_t)v[3] << 24;
    return 0;
}

static int chip_write(uint32_t address, uint32_t value)
{
    uint8_t v[4] = { value, value >> 8, value >> 16, value >> 24 };
    if (select_window(address) != 0) return -1;
    return sdio_write_data(CHIP, (address & (WINDOW_SIZE - 1)) | WINDOW_WORDS, v, 4);
}

// Any amount of its memory, size = a multiple of 4
static int chip_copy(uint32_t address, uint8_t *data, uint32_t size, int writing)
{
    while (size > 0) {
        uint32_t at = address & (WINDOW_SIZE - 1), n = WINDOW_SIZE - at;
        if (n > size) n = size;
        if (select_window(address) != 0) return -1;
        if (writing ? sdio_write_data(CHIP, at | WINDOW_WORDS, data, n)
                    : sdio_read_data(CHIP, at | WINDOW_WORDS, data, n)) return -1;
        address += n;
        data    += n;
        size    -= n;
    }
    return 0;
}

// The registers on the bus only answer with a clock
static int start_clock(void)
{
    int v;
    if (sdio_write(CHIP, CHIP_CLOCK, IGNORE_CHIP | REQUEST_ALP) != 0) return -1;
    uint64_t start = micros();
    do {
        v = sdio_read(CHIP, CHIP_CLOCK);
        if (v < 0) return -1;
        if (v & (HAVE_ALP | HAVE_HT)) break;
    } while (micros() - start < 100000);
    if (!(v & (HAVE_ALP | HAVE_HT))) return -1;
    if (sdio_write(CHIP, CHIP_CLOCK, IGNORE_CHIP | FORCE_ALP) != 0) return -1;
    wait(65);
    return sdio_write(CHIP, CHIP_PULLUPS, 0);
}

static int fail(const char *step)
{
    log_start(LOG_NOTICE, "wlan");
    print(step);
    print(" failed");
    if (sdio_has_failed) {
        print(", last error: command ");  print_decimal(sdio_failed_command);
        print(", argument ");             print_hex(sdio_failed_argument);
        print(", status ");               print_hex(sdio_failed_status);
    }
    log_end();
    return 0;
}

int wlan_open(const struct wlan_slot *slot)
{
    uint32_t id;
    window = 1;
    chip   = 0;

    // The firmware may have started from the WLAN, so begin from scratch
    slot->power(0);
    wait(10000);
    slot->power(1);
    wait(150000);                   // as in the device tree

    int r = sdio_init(slot->base, slot->clock);
    if (r != SDIO_OK) {
        log_start(LOG_NOTICE, "wlan");
        print("controller version ");  print_hex(*(volatile uint32_t *)(slot->base + 0xFC));
        print(", clock ");             print_decimal(slot->clock);
        print(", step: ");             print(sdio_step);
        print(", answer ");            print_hex(sdio_ocr);
        print(", state ");             print_hex(*(volatile uint32_t *)(slot->base + 0x24));
        print(" ");                    print_hex(*(volatile uint32_t *)(slot->base + 0x2C));
        log_end();
    }
    if (r == SDIO_NOTHING) return fail("waking up the chip");
    if (r != SDIO_OK)      return fail("identifying the chip");
    log_start(LOG_NOTICE, "wlan");
    print("something answers, functions: ");
    print_decimal(sdio_functions());
    log_end();

    if (sdio_block_size(1, 64) != 0 || sdio_block_size(2, 512) != 0)
        return fail("setting the block size");
    if (sdio_enable(CHIP) != 0) return fail("enabling function 1");
    if (start_clock() != 0)     return fail("starting the clock");
    if (chip_read(COMMON, &id) != 0) return fail("reading the chip number");

    // Number in bits 0 to 15, revision in 16 to 19
    uint32_t revision = id >> 16 & 15;
    log_start(LOG_NOTICE, "wlan");
    print("chip ");             print_digits(id & 0xFFFF, 4);
    print(", revision ");       print_decimal(revision);
    print(", ");
    if ((id & 0xFFFF) != 0x4345) print("unknown");
    else                         print(revision == 9 ? "43456" : "43455");
    print(" (");                print_hex(id);
    print(")");
    log_end();
    if ((id & 0xFFFF) != 0x4345) return 0;
    chip = revision == 9 ? "43456" : "43455";
    return 1;
}

// ---- Cores ----

// The chip consists of several cores. Each one has its registers at base, and at wrap
// the ones that turn it on and off. The chip has a list of them in ROM
#define CORE_COMMON 0x800
#define CORE_RADIO  0x812
#define CORE_POWER  0x827
#define CORE_SDIO   0x829
#define CORE_ARM    0x83E           // a Cortex-R4, it runs the program

static struct core {
    uint32_t id, revision, base, wrap;
} cores[24];
static uint32_t core_count;

static struct core *find_core(uint32_t id)
{
    for (uint32_t i = 0; i < core_count; i++)
        if (cores[i].id == id) return &cores[i];
    return 0;
}

// What an entry of the list is. Bit 3 of an address: it has 64 bits
#define ENTRY_TYPE(v)    ((v) & 15)
#define ENTRY_CORE       1          // two of them, the second one has the revision
#define ENTRY_MASTER     3
#define ENTRY_ADDRESS    5
#define ENTRY_END        15
#define IS_ADDRESS(v)    ((ENTRY_TYPE(v) & ~8u) == ENTRY_ADDRESS)
#define ADDRESS_SIZE(v)  ((v) >> 4 & 3) // 0 = 4 KB, 1 = 8 KB, 3 = in the next entry
#define ADDRESS_KIND(v)  ((v) >> 6 & 3) // 0 = registers, 2 and 3 = turn on and off

static int read_cores(void)
{
    uint32_t at, v, wanted_kind = 0;
    struct core *c = 0;
    core_count = 0;
    if (chip_read(COMMON + CORE_LIST, &at) != 0) return -1;
    for (int i = 0; i < 512; i++) {
        if (chip_read(at, &v) != 0) return -1;
        at += 4;
        if (ENTRY_TYPE(v) == ENTRY_END) return 0;
        if (ENTRY_TYPE(v) == ENTRY_CORE) {
            uint32_t second;
            if (chip_read(at, &second) != 0) return -1;
            at += 4;
            if (core_count == sizeof cores / sizeof *cores) return -1;
            c = &cores[core_count++];
            *c = (struct core){ .id = v >> 8 & 0xFFF, .revision = second >> 24 };
            wanted_kind = 2;
        } else if (ENTRY_TYPE(v) == ENTRY_MASTER) {
            wanted_kind = 3;
        } else if (IS_ADDRESS(v)) {
            if (v & 8) at += 4;
            uint32_t size = ADDRESS_SIZE(v);
            if (size == 3) {
                uint32_t more;
                if (chip_read(at, &more) != 0) return -1;
                at += more & 8 ? 8 : 4;
            }
            if (!c || size > 1) continue;
            if (ADDRESS_KIND(v) == 0 && !c->base) c->base = v & 0xFFFFF000;
            if (ADDRESS_KIND(v) == wanted_kind && !c->wrap) c->wrap = v & 0xFFFFF000;
        }
    }
    return -1;
}

// At wrap. The bits from 2 on have a different meaning in every core
#define CORE_CONTROL 0x408
#define   CORE_CLOCK   1u
#define   CORE_FORCE   2u           // clock even while it is in reset
#define   ARM_HALT     0x20u
#define   RADIO_CLOCK  0x04u
#define   RADIO_RESET  0x08u
#define CORE_RESET   0x800

// before = control bits while it goes into reset, during = in reset
static int core_stop(const struct core *c, uint32_t before, uint32_t during)
{
    uint32_t v;
    if (chip_read(c->wrap + CORE_RESET, &v) != 0) return -1;
    if (!(v & 1)) {
        if (chip_write(c->wrap + CORE_CONTROL, before | CORE_FORCE | CORE_CLOCK) != 0 ||
            chip_read(c->wrap + CORE_CONTROL, &v) != 0 ||
            chip_write(c->wrap + CORE_RESET, 1) != 0) return -1;
        wait(20);
        for (int i = 0; i < 300; i++) {
            if (chip_read(c->wrap + CORE_RESET, &v) != 0) return -1;
            if (v == 1) break;
        }
        if (v != 1) return -1;
    }
    if (chip_write(c->wrap + CORE_CONTROL, during | CORE_FORCE | CORE_CLOCK) != 0)
        return -1;
    return chip_read(c->wrap + CORE_CONTROL, &v);
}

static int core_restart(const struct core *c, uint32_t before, uint32_t during,
                        uint32_t after)
{
    uint32_t v;
    if (core_stop(c, before, during) != 0) return -1;
    for (int i = 0; ; i++) {
        if (chip_read(c->wrap + CORE_RESET, &v) != 0) return -1;
        if (!(v & 1)) break;
        if (i == 50 || chip_write(c->wrap + CORE_RESET, 0) != 0) return -1;
        wait(60);
    }
    if (chip_write(c->wrap + CORE_CONTROL, after | CORE_CLOCK) != 0) return -1;
    return chip_read(c->wrap + CORE_CONTROL, &v);
}

// ---- Loading the program ----

#define RAM_START    0x198000u      // of the chip 4345
#define ARM_BANKS    0x04           // registers of CORE_ARM
#define ARM_BANK     0x40
#define ARM_BANKINFO 0x44
static uint32_t ram_size;

#define PIECE 16384                 // so much at once
static uint8_t piece[PIECE] __attribute__((aligned(8), section(".bss.network")));
static uint8_t check[PIECE] __attribute__((aligned(8), section(".bss.network")));

static struct core *arm, *sdio, *power;

// Everything is as after turning it on, except that the program does not run
static int prepare(void)
{
    uint32_t v;
    if (read_cores() != 0) return -1;
    struct core *radio = find_core(CORE_RADIO);
    arm   = find_core(CORE_ARM);
    sdio  = find_core(CORE_SDIO);
    power = find_core(CORE_COMMON);
    if (!arm || !sdio || !power || !arm->wrap || !sdio->base || !power->base) return -1;
    if (chip_read(COMMON + ABILITIES_2, &v) != 0) return -1;
    if (power->revision >= 35 && v & POWER_CORE && find_core(CORE_POWER))
        power = find_core(CORE_POWER);

    if (chip_read(arm->wrap + CORE_CONTROL, &v) != 0 ||
        core_restart(arm, v & ARM_HALT, ARM_HALT, ARM_HALT) != 0) return -1;
    if (radio && core_stop(radio, RADIO_RESET | RADIO_CLOCK, RADIO_CLOCK) != 0)
        return -1;

    uint32_t banks;
    if (chip_read(arm->base + ARM_BANKS, &banks) != 0) return -1;
    banks = (banks & 15) + (banks >> 4 & 15);
    ram_size = 0;
    for (uint32_t i = 0; i < banks; i++) {
        if (chip_write(arm->base + ARM_BANK, i) != 0 ||
            chip_read(arm->base + ARM_BANKINFO, &v) != 0) return -1;
        ram_size += ((v & 0x7F) + 1) * (v & 0x200 ? 1024 : 8192);
    }

    int b;
    if (sdio->revision >= 12) {
        if ((b = sdio_read(CHIP, SLEEP)) < 0 ||
            sdio_write(CHIP, SLEEP, b | STAY_AWAKE) != 0) return -1;
    }
    if ((b = sdio_read(0, CARD_CONTROL)) < 0 ||
        sdio_write(0, CARD_CONTROL, b | RESET_WLAN) != 0) return -1;
    if (chip_read(power->base + POWER_CONTROL, &v) != 0 ||
        chip_write(power->base + POWER_CONTROL, v | POWER_RELOAD) != 0) return -1;
    return sdio_disable(2);
}

// Wait for a clock, bits = all of these. request = value for CHIP_CLOCK
static int get_clock(uint8_t request, uint8_t bits)
{
    if (sdio_write(CHIP, CHIP_CLOCK, request) != 0) return -1;
    uint64_t start = micros();
    for (;;) {
        int v = sdio_read(CHIP, CHIP_CLOCK);
        if (v < 0) return -1;
        if (bits ? (v & bits) == bits : v & (HAVE_ALP | HAVE_HT)) return 0;
        if (micros() - start > 3000000) return -1;
        wait(1000);
    }
}

// Write a piece and read it back, one wrong bit would be hard to find later
static int load(uint32_t address, uint32_t size)
{
    if (chip_copy(address, piece, size, 1) != 0 ||
        chip_copy(address, check, size, 0) != 0) return -1;
    for (uint32_t i = 0; i < size; i++)
        if (piece[i] != check[i]) return -1;
    return 0;
}

#define DIRECTORY "a:\\dos\\firmware\\brcmfmac"

static int open_file(const char *ending)
{
    char path[64];
    int n = 0;
    const char *parts[] = { DIRECTORY, chip, "-sdio", ending };
    for (unsigned i = 0; i < 4; i++)
        for (const char *p = parts[i]; *p; p++) path[n++] = *p;
    path[n] = 0;
    int file = file_open(path, OPEN_READ);
    if (file < 0) {
        log_start(LOG_NOTICE, "wlan");
        print("cannot open ");
        print(path);
        log_end();
    }
    return file;
}

// Returns the first four bytes, there the program begins. 0 = error
static uint32_t load_program(uint32_t *size)
{
    uint32_t first = 0;
    int64_t n = 0;
    *size = 0;
    int file = open_file(".bin");
    if (file < 0) return 0;
    while ((n = file_read(file, piece, PIECE)) > 0) {
        if (*size == 0)
            first = piece[0] | piece[1] << 8 | piece[2] << 16 | (uint32_t)piece[3] << 24;
        while (n % 4) piece[n++] = 0;
        if (*size + n > ram_size || load(RAM_START + *size, n) != 0) {
            fail("loading the firmware");
            first = 0;
            break;
        }
        *size += n;
    }
    file_close(file);
    return n < 0 ? 0 : first;
}

// The settings are lines of text. The chip wants them at the end of its memory, with 0
// instead of line ends and without comments, and behind them their size in words
static int load_settings(uint32_t program)
{
    int file = open_file(".txt");
    if (file < 0) return -1;
    int64_t size = file_read(file, check, PIECE);
    file_close(file);
    if (size <= 0 || size >= PIECE - 16) return -1;

    uint32_t n = 0, start = 0;                  // start = of this line
    int comment = 0;
    for (int64_t i = 0; i < size; i++) {
        uint8_t c = check[i];
        if (c == '\n') {
            if (n > start) piece[n++] = 0;
            start   = n;
            comment = 0;
        } else if (c == '#' && n == start) {
            comment = 1;
        } else if (!comment && c != '\r') {
            piece[n++] = c;
        }
    }
    do piece[n++] = 0; while (n % 4);
    uint32_t words = n / 4;
    piece[n++] = words;
    piece[n++] = words >> 8;
    piece[n++] = ~words;
    piece[n++] = ~words >> 8;
    if (program + n > ram_size || load(RAM_START + ram_size - n, n) != 0)
        return fail("loading the settings") - 1;
    return 0;
}

// ---- Messages ----

// Registers of CORE_SDIO
#define EVENTS_CHIP  0x20           // what happened, writing 1 clears it
#define   EVENTS_FOR_US 0x200000F0u
#define   EVENT_MESSAGE 0x40u       // there is something in the queue
#define   EVENT_MAIL    0x80u
#define EVENTS_MASK  0x24
#define MAIL_TO_CHIP 0x40
#define   MAIL_TAKEN    2
#define DATA_TO_CHIP 0x48
#define   OUR_VERSION   (4u << 16)
#define DATA_TO_US   0x4C
#define   PROGRAM_DIED  0x10u

// Function 2 is a queue for messages in both directions. Each one begins with
// its size, the same inverted and then a second header
#define QUEUE     2
#define HEADERS   12
#define FOR_COMMANDS 0              // channel
#define FOR_EVENTS   1
#define FOR_PACKETS  2
struct message {
    uint16_t size, inverted;
    uint8_t  number, channel, next_size, data_at;
    uint8_t  flow, allowed;         // we may send up to this number
    uint16_t unused;
    // For commands
    uint32_t command, length, flags;
    int32_t  status;
    uint8_t  data[4096 - HEADERS - 16];
};
#define COMMAND_HEADER 16
#define FLAG_ERROR     1u
#define FLAG_SET       2u

static struct message message __attribute__((aligned(8), section(".bss.network")));
static uint8_t  number, allowed;
static uint16_t request;
static int      queue_filled;       // the chip has told that there is something in it
static int      ready;              // the program runs and has all it needs

// Packets from the network, until lwIP fetches them
#define PACKETS     64
#define PACKET_ROOM 1600
static struct {
    uint32_t size;
    uint8_t  data[PACKET_ROOM];
} packets[PACKETS] __attribute__((aligned(8), section(".bss.network")));
static uint32_t packet_first, packet_count;
static uint32_t sent, received, dropped;

static uint32_t rounded(uint32_t size)
{
    return size > 512 ? (size + 511) & ~511u : (size + 3) & ~3u;
}

// The program reports with this that it is ready, and that it has crashed
static int look_for_mail(void)
{
    uint32_t events, mail;
    if (chip_read(sdio->base + EVENTS_CHIP, &events) != 0) return -1;
    events &= EVENTS_FOR_US;
    if (events & EVENT_MESSAGE) queue_filled = 1;
    if (events && chip_write(sdio->base + EVENTS_CHIP, events) != 0) return -1;
    if (!(events & EVENT_MAIL)) return 0;
    if (chip_read(sdio->base + DATA_TO_US, &mail) != 0 ||
        chip_write(sdio->base + MAIL_TO_CHIP, MAIL_TAKEN) != 0) return -1;
    return mail & PROGRAM_DIED ? -1 : 0;
}

// Fetch the next message. 1 = there is one, 0 = none, -1 = error
static int receive(void)
{
    uint8_t *p = (uint8_t *)&message;
    if (select_window(COMMON) != 0 ||
        sdio_read_queue(QUEUE, WINDOW_WORDS, p, HEADERS) != 0) return -1;
    if (message.size == 0 && message.inverted == 0) return 0;
    if ((message.size ^ message.inverted) != 0xFFFF || message.size < HEADERS ||
        message.size > sizeof message) return -1;
    allowed = message.allowed;
    uint32_t rest = (message.size - HEADERS + 3) & ~3u;
    if (rest && sdio_read_queue(QUEUE, WINDOW_WORDS, p + HEADERS, rest) != 0) return -1;
    return 1;
}

static void take_event(const uint8_t *p, uint32_t size);
static void take_login_packet(const uint8_t *p, uint32_t size);
static int  own_login;          // the chip cannot do WPA2, see join()

// Packets and events begin with four more bytes. The last one tells how many follow
// that have no meaning for us, in units of 4
#define PACKET_HEADER 4

static void take_packet(const uint8_t *p, uint32_t size)
{
    if (size < PACKET_HEADER || size < PACKET_HEADER + 4u * p[3]) return;
    size -= PACKET_HEADER + 4 * p[3];
    p    += PACKET_HEADER + 4 * p[3];
    if (size < 14) return;
    if (own_login && (p[12] << 8 | p[13]) == WPA_PACKET) {
        take_login_packet(p, size);
        return;
    }
    if (packet_count == PACKETS || size > PACKET_ROOM) {
        dropped++;
        return;
    }
    uint32_t at = (packet_first + packet_count++) % PACKETS;
    packets[at].size = size;
    __builtin_memcpy(packets[at].data, p, size);
    received++;
}

// Everything that is not the answer to a command
static void take_message(void)
{
    if (message.data_at < HEADERS || message.data_at > message.size) return;
    const uint8_t *p = (uint8_t *)&message + message.data_at;
    uint32_t size = message.size - message.data_at;
    if ((message.channel & 15) == FOR_EVENTS)  take_event(p, size);
    if ((message.channel & 15) == FOR_PACKETS) take_packet(p, size);
}

#define DO_UP             2
#define GET_RATE          12        // in 500 kbit/s
#define SET_LOGIN         22        // 0 = the usual one, also for WPA2
#define SET_NAME          26        // and connect
#define DO_LEAVE          52
#define SET_SLEEP         86        // 0 = never turn off the receiver for a while
#define GET_SIGNAL        127
#define SET_CIPHERS       134
#define   CIPHER_TKIP       2
#define   CIPHER_AES        4
#define SET_METHODS       165
#define   METHOD_WPA2_PSK   0x80
#define SET_PASSWORD      268
#define SET_INFRA         20        // networks with an access point
#define SET_CHANNEL_TIME  185       // in ms
#define SET_UNJOINED_TIME 187
#define SET_LISTEN_TIME   258
#define GET_VARIABLE 262
#define SET_VARIABLE 263

// What we send. Not the same as message, where something may arrive meanwhile
static struct message out __attribute__((aligned(8), section(".bss.network")));

static void take_message(void);

// The chip tells with every message how many more it can take. Wait until it has room
static int wait_for_room(uint32_t time)
{
    uint64_t start = micros();
    while ((uint8_t)(allowed - number) == 0 || (uint8_t)(allowed - number) >= 128) {
        if (micros() - start > time) return -1;
        int r = receive();
        if (r < 0) return -1;
        if (r > 0) take_message();
        else       wait(50);
    }
    return 0;
}

// Send what is in out behind the headers, total = with them
static int send(uint32_t channel, uint32_t total)
{
    out.size      = total;
    out.inverted  = ~total;
    out.number    = number;
    out.channel   = channel;
    out.next_size = 0;
    out.data_at   = HEADERS;
    out.flow      = out.allowed = 0;
    out.unused    = 0;
    __builtin_memset((uint8_t *)&out + total, 0, rounded(total) - total);
    if (select_window(COMMON) != 0 ||
        sdio_write_data(QUEUE, WINDOW_WORDS, &out, rounded(total)) != 0) return -1;
    number++;
    return 0;
}

// The command is in message.data, size bytes, and its answer, too. 0 = OK, otherwise
// the error of the chip (negative) or this
#define NO_ANSWER (-1000)
static int command(uint32_t what, uint32_t flags, uint32_t size)
{
    uint8_t *p = (uint8_t *)&message;
    if (size > sizeof message.data) return NO_ANSWER;
    __builtin_memcpy(out.data, message.data, size);
    if (wait_for_room(100000) != 0) return NO_ANSWER;
    request++;
    out.command = what;
    out.length  = size;
    out.flags   = flags | (uint32_t)request << 16;
    out.status  = 0;
    int r = send(FOR_COMMANDS, HEADERS + COMMAND_HEADER + size);
    __builtin_memset(out.data, 0, size);            // it can be a password
    if (r != 0) return NO_ANSWER;

    uint64_t start = micros();
    while (micros() - start < 2000000) {
        if (look_for_mail() != 0) return NO_ANSWER;
        r = receive();
        if (r < 0) return NO_ANSWER;
        if (r == 0) {
            wait(micros() - start < 2000 ? 50 : 500);
            continue;
        }
        if ((message.channel & 15) != FOR_COMMANDS) {
            take_message();
            continue;
        }
        // There may be room between the headers and the data
        if (message.data_at < HEADERS ||
            message.size < message.data_at + COMMAND_HEADER) continue;
        uint32_t gap = message.data_at - HEADERS;
        if (gap) {
            uint32_t n = message.size - message.data_at;
            for (uint32_t i = HEADERS; i < HEADERS + n; i++) p[i] = p[i + gap];
        }
        if (message.flags >> 16 != request) continue;
        if (message.flags & FLAG_ERROR) return message.status < 0 ? message.status : -1;
        return 0;
    }
    return NO_ANSWER;
}

// Variables have names. The value follows the 0 at the end, in the answer it is at
// the beginning
static uint32_t put_name(const char *name)
{
    uint32_t n = 0;
    do message.data[n] = name[n]; while (name[n++]);
    return n;
}

static int get_variable(const char *name, uint32_t size)
{
    uint32_t n = put_name(name);
    __builtin_memset(message.data + n, 0, size);
    return command(GET_VARIABLE, 0, n + size);
}

static int set_number(uint32_t what, uint32_t value)
{
    uint8_t v[4] = { value, value >> 8, value >> 16, value >> 24 };
    __builtin_memcpy(message.data, v, 4);
    return command(what, FLAG_SET, 4);
}

static int set_variable(const char *name, uint32_t value)
{
    uint32_t n = put_name(name);
    uint8_t v[4] = { value, value >> 8, value >> 16, value >> 24 };
    __builtin_memcpy(message.data + n, v, 4);
    return command(SET_VARIABLE, FLAG_SET, n + 4);
}

// What the chip may do in which country. It goes there as a variable in pieces
#define RULES_PIECE  1400
#define RULES_FIRST  2
#define RULES_LAST   4
#define RULES_TYPE   0x1000         // version 1 of this header
static int load_rules(void)
{
    int file = open_file(".clm_blob");
    if (file < 0) return -1;
    int64_t size = file_seek(file, 0, SEEK_FROM_END), at = 0;
    int r = size <= 0 || file_seek(file, 0, SEEK_FROM_START) != 0;
    while (r == 0 && at < size) {
        uint32_t n = put_name("clmload");
        int64_t got = file_read(file, message.data + n + 12, RULES_PIECE);
        if (got <= 0) {
            r = -1;
            break;
        }
        uint16_t flags = RULES_TYPE | (at == 0 ? RULES_FIRST : 0)
                       | (at + got == size ? RULES_LAST : 0);
        uint8_t header[12] = { flags, flags >> 8, 2, 0, got, got >> 8 };
        __builtin_memcpy(message.data + n, header, 12);
        r = command(SET_VARIABLE, FLAG_SET, n + 12 + got);
        at += got;
    }
    file_close(file);
    return r;
}

// ---- Looking for networks ----

#define EVENT_SCAN     69
#define EVENT_TYPES    139
#define STATUS_DONE    0
#define STATUS_PARTIAL 8            // has found one or more, there may be others

static struct wlan_network found[64] __attribute__((section(".bss.network")));
static uint32_t found_count;
static int      scanning;           // 1 = the chip is looking
static int      scan_status;        // what it has said at the end
static uint64_t scan_start;

static uint32_t little16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t little32(const uint8_t *p) { return little16(p) | little16(p + 2) << 16; }
static uint32_t big16(const uint8_t *p)    { return p[0] << 8 | p[1]; }
static uint32_t big32(const uint8_t *p)    { return big16(p) << 16 | big16(p + 2); }

// The methods to log in, from RSN (WPA2 and 3) or the older one of Microsoft (WPA).
// Both have the same structure: version, cipher for all, number of ciphers, these,
// number of methods, these. maker = the first three bytes of each
static uint32_t methods(const uint8_t *p, uint32_t size, uint32_t maker, uint32_t wpa)
{
    uint32_t security = 0;
    if (size < 8) return wpa;
    uint32_t at = 8 + 4 * little16(p + 6);
    if (at + 2 > size) return wpa;
    uint32_t count = little16(p + at);
    for (at += 2; count > 0 && at + 4 <= size; count--, at += 4) {
        if (big32(p + at) >> 8 != maker) continue;
        switch (p[at + 3]) {
            case 1: case 3: case 5:             // 802.1X
                security |= wpa | WLAN_ENTERPRISE;
                break;
            case 2: case 4: case 6:             // common password
                security |= wpa;
                break;
            case 8: case 9: case 24: case 25:   // SAE
                security |= WLAN_WPA3;
                break;
            case 11: case 12: case 13:          // 802.1X, stronger
                security |= WLAN_WPA3 | WLAN_ENTERPRISE;
                break;
            case 18:
                security |= WLAN_OWE;
                break;
        }
    }
    return security ? security : wpa;
}

// The elements that the network sends about itself: number, size, content
static uint32_t find_security(const uint8_t *p, uint32_t size)
{
    uint32_t security = 0;
    while (size >= 2 && p[1] + 2u <= size) {
        uint32_t n = p[1];
        if (p[0] == 48)
            security |= methods(p + 2, n, 0x000FAC, WLAN_WPA2);
        else if (p[0] == 221 && n >= 4 && big32(p + 2) == 0x0050F201)
            security |= methods(p + 6, n - 4, 0x0050F2, WLAN_WPA);
        p    += n + 2;
        size -= n + 2;
    }
    return security;
}

// The channel that all devices of the network understand. A wide one consists of up to
// four with 20 MHz each, the description has the middle of them and which one it is
static uint32_t main_channel(uint32_t description)
{
    uint32_t channel = description & 0xFF, part = description >> 8 & 7;
    switch (description >> 11 & 7) {
        case 3:  return channel - 2 + 4 * part;     // 40 MHz
        case 4:  return channel - 6 + 4 * part;     // 80 MHz
        default: return channel;
    }
}

// Places in the description of a network
#define NETWORK_LENGTH    4
#define NETWORK_ADDRESS   8
#define NETWORK_ABILITIES 16
#define   NEEDS_KEY         0x10
#define NETWORK_NAME_SIZE 18
#define NETWORK_NAME      19
#define NETWORK_CHANNELS  72
#define NETWORK_SIGNAL    78
#define NETWORK_CHANNEL   88        // 0 = see NETWORK_CHANNELS
#define NETWORK_ELEMENTS  116
#define NETWORK_ELEMENTS_SIZE 120
#define NETWORK_SIZE      128

static void take_network(const uint8_t *p, uint32_t size)
{
    struct wlan_network n;
    __builtin_memset(&n, 0, sizeof n);
    n.name_length = p[NETWORK_NAME_SIZE] <= 32 ? p[NETWORK_NAME_SIZE] : 32;
    __builtin_memcpy(n.name, p + NETWORK_NAME, n.name_length);
    int hidden = 1;                     // some send zeros instead of their name
    for (uint32_t i = 0; i < n.name_length; i++)
        if (n.name[i]) hidden = 0;
    if (hidden) n.name_length = 0;
    __builtin_memcpy(n.address, p + NETWORK_ADDRESS, 6);
    n.channel = p[NETWORK_CHANNEL] ? p[NETWORK_CHANNEL]
                                   : main_channel(little16(p + NETWORK_CHANNELS));
    n.signal  = (int16_t)little16(p + NETWORK_SIGNAL);
    uint32_t at = little16(p + NETWORK_ELEMENTS);
    uint32_t elements = little32(p + NETWORK_ELEMENTS_SIZE);
    if (at <= size && elements <= size - at)
        n.security = find_security(p + at, elements);
    if (little16(p + NETWORK_ABILITIES) & NEEDS_KEY) n.security |= WLAN_ENCRYPTED;

    // The chip reports some of them several times. If there are too many, the
    // strongest ones win
    uint32_t place = found_count, weakest = 0;
    for (uint32_t i = 0; i < found_count; i++) {
        if (__builtin_memcmp(found[i].address, n.address, 6) == 0) {
            if (!n.name_length) {
                n.name_length = found[i].name_length;
                __builtin_memcpy(n.name, found[i].name, 32);
            }
            if (found[i].signal > n.signal) n.signal = found[i].signal;
            found[i] = n;
            return;
        }
        if (found[i].signal < found[weakest].signal) weakest = i;
    }
    if (found_count < sizeof found / sizeof *found) found_count++;
    else if (found[place = weakest].signal >= n.signal) return;
    found[place] = n;
}

// Events look like packets. Numbers in their headers are big-endian, the ones behind
// them are not
#define EVENT_FLAGS   26
#define EVENT_REASON  36
#define EVENT_MAKER   19
#define EVENT_TYPE    28
#define EVENT_STATUS  32
#define EVENT_SIZE    44
#define EVENT_DATA    72
#define RESULT_HEADER 12

static void take_connection_event(uint32_t type, uint32_t status, uint32_t reason,
                                  uint32_t flags);

static void take_event(const uint8_t *p, uint32_t size)
{
    if (size < PACKET_HEADER) return;
    uint32_t skip = PACKET_HEADER + 4 * p[3];
    if (size < skip + EVENT_DATA) return;
    p    += skip;
    size -= skip;
    if (big16(p + 12) != 0x886C || big32(p + EVENT_MAKER) >> 8 != 0x001018 ||
        big16(p + 22) != 1 || big32(p + EVENT_SIZE) > size - EVENT_DATA) return;
    uint32_t status = big32(p + EVENT_STATUS), type = big32(p + EVENT_TYPE);
    if (type != EVENT_SCAN) {
        take_connection_event(type, status, big32(p + EVENT_REASON),
                              big16(p + EVENT_FLAGS));
        return;
    }
    if (!scanning) return;
    if (status != STATUS_PARTIAL) {
        scanning    = 0;
        scan_status = status;
        return;
    }
    size = big32(p + EVENT_SIZE);
    p   += EVENT_DATA;
    if (size < RESULT_HEADER) return;
    uint32_t count = little16(p + 10);
    p    += RESULT_HEADER;
    size -= RESULT_HEADER;
    while (count-- > 0 && size >= NETWORK_SIZE) {
        uint32_t n = little32(p + NETWORK_LENGTH);
        if (n < NETWORK_SIZE || n > size) break;
        take_network(p, n);
        p    += n;
        size -= n;
    }
}

// For the connection
#define EVENT_NAME      0           // the end of SET_NAME
#define EVENT_LOGIN     3
#define EVENT_KICKED    6           // the network has ended the connection
#define EVENT_LEFT      11
#define EVENT_KICKED_2  12
#define EVENT_LINK      16          // bit 0 of the flags: 1 = connected
#define EVENT_KEYS      46          // what came out of agreeing on the keys

// Once after the start
static int turn_on(void)
{
    static const uint8_t wanted[] = {
        EVENT_NAME, EVENT_LOGIN, EVENT_KICKED, EVENT_LEFT, EVENT_KICKED_2, EVENT_LINK,
        EVENT_KEYS, EVENT_SCAN
    };
    uint32_t n = put_name("event_msgs");
    uint8_t *events = message.data + n;         // one bit for each
    __builtin_memset(events, 0, (EVENT_TYPES + 7) / 8);
    for (uint32_t i = 0; i < sizeof wanted; i++)
        events[wanted[i] / 8] |= 1 << wanted[i] % 8;
    int r = command(SET_VARIABLE, FLAG_SET, n + (EVENT_TYPES + 7) / 8);
    if (r == 0) r = set_number(SET_CHANNEL_TIME, 40);
    if (r == 0) r = set_number(SET_UNJOINED_TIME, 40);
    if (r == 0) r = set_number(SET_LISTEN_TIME, 120);
    if (r == 0) r = set_number(DO_UP, 0);
    if (r == 0) r = set_number(SET_INFRA, 1);
    if (r != 0) return r;

    // The chip could do a part of the work for TCP/IP, and send several packets at once
    // to us. We want neither of them. Not every firmware knows all of these
    static const char *const off[] = { "bus:txglom", "arp_ol", "arpoe", "ndoe", "toe" };
    for (uint32_t i = 0; i < sizeof off / sizeof *off; i++)
        if (set_variable(off[i], 0) == NO_ANSWER) return NO_ANSWER;
    return set_number(SET_SLEEP, 0) == NO_ANSWER ? NO_ANSWER : 0;
}

// On all channels, for all names and only listening
static int start_scan(void)
{
    uint32_t n = put_name("escan");
    uint8_t *p = message.data + n;
    __builtin_memset(p, 0, 72);
    p[0] = 1;                                   // version
    p[4] = 1;                                   // start
    p[6] = 0x34;                                // any number
    p[7] = 0x12;
    __builtin_memset(p + 44, 0xFF, 6);          // address of the network
    p[50] = 2;                                  // all kinds of networks
    p[51] = 1;                                  // only listen
    __builtin_memset(p + 52, 0xFF, 16);         // usual times
    found_count = 0;
    scanning    = 1;
    scan_start  = micros();
    int r = command(SET_VARIABLE, FLAG_SET, n + 72);
    if (r != 0) scanning = 0;
    return r;
}

static void failed_answer(const char *what, int r);
static void show_log(void);

static void chip_died(const char *what);

// Take what the chip has for us, as long as there is room for it
static int empty_queue(void)
{
    static uint64_t last;
    if (look_for_mail() != 0) {
        chip_died("receiving");
        return -1;
    }
    // Usually it tells when there is something. This is only in case we missed it
    if (!queue_filled && micros() - last < 10000) return 0;
    last = micros();
    while (packet_count < PACKETS) {
        int r = receive();
        if (r < 0) {
            chip_died("receiving");
            return -1;
        }
        if (r == 0) {
            queue_filled = 0;
            break;
        }
        take_message();
    }
    return 0;
}

static int connecting(void);

// While this waits, its program may be ended or the other core may come. So the state is
// not here: whoever comes waits for the same search. It is only too old if nobody has
// waited for its end
int64_t wlan_scan(struct wlan_network *networks, uint64_t max)
{
    if (!ready) return ERR_NETWORK;
    while (connecting()) {              // the chip cannot do both
        keep_waiting();
        wlan_poll();
    }
    if (!ready || empty_queue() != 0) return ERR_NO_ANSWER;
    if (!scanning || micros() - scan_start > 10000000) {
        int r = start_scan();
        if (r != 0) {
            failed_answer("looking for networks", r);
            return ERR_NO_ANSWER;
        }
    }
    while (scanning) {
        if (micros() - scan_start > 15000000) {
            scanning = 0;
            log_text(LOG_NOTICE, "wlan", "looking for networks takes too long");
            return ERR_NO_ANSWER;
        }
        keep_waiting();
        if (!ready || empty_queue() != 0) return ERR_NO_ANSWER;
    }
    if (scan_status != STATUS_DONE) {
        log_start(LOG_NOTICE, "wlan");
        print("looking for networks ended with status ");
        print_decimal(scan_status);
        log_end();
        return ERR_NO_ANSWER;
    }
    uint32_t count = found_count < max ? found_count : max;
    for (uint32_t i = 0; i < count; i++) networks[i] = found[i];
    return count;
}

// ---- Connection ----

// wpa_supplicant.conf, see wlanconf.h. Its passwords never leave the kernel, except to
// the chip
static struct wlan_config config __attribute__((section(".bss.network")));

#define JOIN_TIME   15000000        // so long it may take, in microseconds
#define RETRY_TIME  1000000         // pause before the next network
#define ROUND_TIME  30000000        // pause when none of them has worked

static uint32_t state = NET_DOWN;   // NET_...
static uint32_t error;              // WLAN_...: why the last attempt has failed
static uint32_t current;            // number in config.networks
static uint32_t told[WLAN_NETWORKS];    // the error that dmesg knows already
static int      has_link, has_keys;
static uint32_t last_result;        // error while connecting, 0 = none yet
static uint64_t join_start, next_try;
static int      first_round;        // not all networks have had their chance

static int connecting(void)
{
    return state == NET_TRYING;
}

int wlan_up(void)
{
    return ready && state == NET_UP;
}

// Names come from outside, so only print what cannot do any harm
static void print_name(const struct wlan_login *login)
{
    char c[2] = { 0, 0 };
    for (uint32_t i = 0; i < login->name_length; i++) {
        c[0] = login->name[i] >= ' ' && login->name[i] < 127 ? login->name[i] : '?';
        print(c);
    }
}

static void chip_died(const char *what)
{
    ready = scanning = 0;
    state = NET_DOWN;
    error = WLAN_LOST;
    fail(what);
    show_log();
}

// The chip of the Pi 400 leaves the agreement on the keys to us, see wpa.h
static uint8_t    our_address[6];
static struct wpa wpa __attribute__((section(".bss.network")));
// Its packets can come while we wait for the answer to a command, so they have to wait
#define LOGIN_PACKETS 4
static struct {
    uint32_t size;
    uint8_t  data[640];
} login_packets[LOGIN_PACKETS] __attribute__((aligned(8), section(".bss.network")));
static uint32_t login_count;

static void take_login_packet(const uint8_t *p, uint32_t size)
{
    // The access point repeats what gets lost
    if (login_count == LOGIN_PACKETS || size > sizeof login_packets[0].data) return;
    login_packets[login_count].size = size;
    __builtin_memcpy(login_packets[login_count++].data, p, size);
}

static int send_packet(const void *data, uint32_t size)
{
    if (wait_for_room(10000) != 0) return -1;
    uint8_t *p = (uint8_t *)&out + HEADERS;
    __builtin_memset(p, 0, PACKET_HEADER);
    p[0] = 2 << 4;                                  // version of this header
    __builtin_memcpy(p + PACKET_HEADER, data, size);
    return send(FOR_PACKETS, HEADERS + PACKET_HEADER + size);
}

// address = for packets to and from there, 0 = for those to everybody
#define KEY_SIZE     164
#define KEY_LENGTH   4              // places in there, the number is at 0
#define KEY_DATA     8
#define KEY_METHOD   112
#define   KEY_AES      4
#define KEY_FLAGS    116
#define   KEY_PRIMARY  2
#define KEY_ADDRESS  156
static int set_key(uint32_t index, const uint8_t key[WPA_KEY], const uint8_t *address)
{
    uint32_t n = put_name("wsec_key");
    uint8_t *p = message.data + n;
    __builtin_memset(p, 0, KEY_SIZE);
    p[0]          = index;
    p[KEY_LENGTH] = WPA_KEY;
    __builtin_memcpy(p + KEY_DATA, key, WPA_KEY);
    p[KEY_METHOD] = KEY_AES;
    if (address) __builtin_memcpy(p + KEY_ADDRESS, address, 6);
    else         p[KEY_FLAGS] = KEY_PRIMARY;
    int r = command(SET_VARIABLE, FLAG_SET, n + KEY_SIZE);
    __builtin_memset(p, 0, KEY_SIZE);
    return r;
}

// Answer the access point and give the chip the keys
static void agree_on_keys(void)
{
    while (login_count > 0) {
        uint8_t answer[WPA_ANSWER_MAX];
        uint32_t size;
        int todo = wpa_receive(&wpa, login_packets[0].data, login_packets[0].size,
                               answer, &size);
        login_count--;
        for (uint32_t i = 0; i < login_count; i++) login_packets[i] = login_packets[i + 1];

        int r = 0;
        if (todo & WPA_ANSWER) r = send_packet(answer, size);
        if (r == 0 && todo & WPA_PAIR_KEY) {
            wait(5000);             // the answer must go out without this key
            r = set_key(0, &wpa.keys[32], wpa.address);
        }
        if (r == 0 && todo & WPA_GROUP) r = set_key(wpa.group_index, wpa.group_key, 0);
        if (r == 0 && todo & WPA_PAIR_KEY) r = set_number(SET_CIPHERS, CIPHER_AES);
        if (r != 0) {
            failed_answer("setting the keys", r);
            if (!last_result) last_result = WLAN_REFUSED;
            return;
        }
        if (todo & WPA_PAIR_KEY) has_keys = 1;
    }
}

static int join_name(const struct wlan_login *login)
{
    __builtin_memset(message.data, 0, 36);
    message.data[0] = login->name_length;
    __builtin_memcpy(message.data + 4, login->name, login->name_length);
    return command(SET_NAME, FLAG_SET, 36);
}

// For a chip that only takes the keys
static int join_ourselves(const struct wlan_login *login)
{
    int secret = login->password[0] != 0;
    if (secret)
        wpa_start(&wpa, our_address, login->password, login->name, login->name_length);
    uint32_t n = put_name("wpaie"), size = secret ? WPA_OFFER : 0;
    __builtin_memcpy(message.data + n, wpa_offer, size);
    int r = command(SET_VARIABLE, FLAG_SET, n + size);
    if (r != 0 && secret) return r;
    r = set_number(SET_METHODS, secret ? METHOD_WPA2_PSK : 0);
    if (r == 0) r = set_number(SET_CIPHERS, secret ? CIPHER_AES : 0);
    if (r == 0) r = set_number(SET_INFRA, 1);
    if (r == 0) r = set_number(SET_LOGIN, 0);
    if (r == 0) set_variable("mfp", 0);
    return r == 0 ? join_name(login) : r;
}

// Tell the chip what it needs and let it connect. The rest comes as events
static int join(const struct wlan_login *login)
{
    int secret = login->password[0] != 0;
    // The name "bsscfg:" means: with the number of the connection in front, we have
    // only number 0. They change how the chip waits for the network, and whether it
    // knows them does not matter
    static const char *const waits[] = { "bsscfg:sup_wpa2_eapver", "bsscfg:sup_wpa_tmo" };
    static const uint32_t values[] = { 0xFFFFFFFF, 5000 };

    command(DO_LEAVE, FLAG_SET, 0);                 // an error if there is nothing to leave
    has_link = has_keys = 0;
    last_result = 0;
    login_count = packet_count = 0;                 // these are from another network
    int r = set_number(SET_CIPHERS, secret ? CIPHER_AES | CIPHER_TKIP : 0);
    if (r != 0) return r;
    // Not every firmware can agree on the keys by itself
    r = set_variable("sup_wpa", secret);
    if (r == NO_ANSWER) return r;
    own_login = r != 0;
    if (own_login) return join_ourselves(login);
    for (int i = 0; i < 2 && r == 0 && secret; i++) {
        uint32_t n = put_name(waits[i]);
        __builtin_memset(message.data + n, 0, 4);
        __builtin_memcpy(message.data + n + 4, &values[i], 4);
        command(SET_VARIABLE, FLAG_SET, n + 8);
    }
    if (r == 0 && secret) {
        wait(2000);
        uint32_t length = 0;
        while (login->password[length]) length++;
        __builtin_memset(message.data, 0, 68);
        message.data[0] = length;
        message.data[2] = 1;                        // as text
        __builtin_memcpy(message.data + 4, login->password, length);
        r = command(SET_PASSWORD, FLAG_SET, 68);
        __builtin_memset(message.data, 0, 68);
    }
    if (r == 0) r = set_number(SET_INFRA, 1);
    if (r == 0) r = set_number(SET_LOGIN, 0);
    if (r == 0) set_variable("mfp", 0);             // WPA3 would need it
    if (r == 0) r = set_number(SET_METHODS, secret ? METHOD_WPA2_PSK : 0);
    return r == 0 ? join_name(login) : r;
}

// Only notes what happens, wlan_poll() decides. An event can come while we wait for the
// answer to a command
#define KEYS_DONE      6
#define NO_SUCH_NAME   3
static void take_connection_event(uint32_t type, uint32_t status, uint32_t reason,
                                  uint32_t flags)
{
    uint32_t result = 0;
    switch (type) {
        case EVENT_NAME:
            if (status != 0 && state == NET_TRYING)
                result = status == NO_SUCH_NAME ? WLAN_NOT_FOUND : WLAN_REFUSED;
            break;
        case EVENT_LOGIN:                       // 2, 5, 6: the chip tries again
            if (status != 0 && status != 2 && status != 5 && status != 6 &&
                state == NET_TRYING)
                result = WLAN_REFUSED;
            break;
        case EVENT_LINK:
            has_link = status == 0 && flags & 1;
            if (!has_link && state == NET_UP) result = WLAN_LOST;
            break;
        case EVENT_KEYS:
            if (status == KEYS_DONE)       has_keys = 1;
            else if (state == NET_TRYING)  result = WLAN_PASSWORD;
            break;
        case EVENT_KICKED:
        case EVENT_KICKED_2:
            // While agreeing on the keys: 2 = they do not fit, 15 = took too long
            if (state == NET_UP)                  result = WLAN_LOST;
            else if (reason == 2 || reason == 15) result = WLAN_PASSWORD;
            else                                  result = WLAN_REFUSED;
            break;
        case EVENT_LEFT:
            if (state == NET_UP) result = WLAN_LOST;
            break;
    }
    if (result && !last_result) last_result = result;
}

static void tell(const char *what)
{
    log_start(LOG_NOTICE, "wlan");
    print_name(&config.networks[current]);
    print(": ");
    print(what);
    log_end();
}

static void failed_to_join(uint32_t result)
{
    static const char *const texts[] = {
        [WLAN_NOT_FOUND] = "not found",
        [WLAN_PASSWORD]  = "no agreement on the keys, is the password right?",
        [WLAN_REFUSED]   = "cannot connect",
        [WLAN_LOST]      = "connection lost",
    };
    if (told[current] != result) tell(texts[result]);
    told[current] = result;
    error    = result;
    state    = NET_DOWN;
    command(DO_LEAVE, FLAG_SET, 0);         // otherwise the chip goes on trying
    has_link = has_keys = 0;
    last_result = 0;
    login_count = 0;
    __builtin_memset(&wpa, 0, sizeof wpa);
    next_try = micros() + RETRY_TIME;
    if (result == WLAN_LOST) {              // the same one may be back at once
        first_round = 1;
        return;
    }
    if (++current == config.count) {
        current     = 0;
        first_round = 0;
        next_try    = micros() + ROUND_TIME;
    }
}

void wlan_poll(void)
{
    if (!ready || empty_queue() != 0) return;
    if (scanning && micros() - scan_start > 15000000) scanning = 0;
    if (config.count == 0) return;
    if (own_login && state != NET_DOWN) agree_on_keys();

    if (state == NET_TRYING) {
        int keys = has_keys || !config.networks[current].password[0];
        if (last_result)
            failed_to_join(last_result);
        else if (has_link && keys) {
            state = NET_UP;
            error = WLAN_OK;
            told[current] = 0;
            tell("connected");
        } else if (micros() - join_start > JOIN_TIME)
            failed_to_join(has_link ? WLAN_PASSWORD : WLAN_REFUSED);
    } else if (state == NET_UP) {
        if (last_result) failed_to_join(last_result);
    } else if (!scanning && micros() >= next_try) {
        state      = NET_TRYING;
        join_start = micros();
        int r = join(&config.networks[current]);
        if (r == NO_ANSWER) {
            chip_died("connecting");
        } else if (r != 0) {
            if (told[current] != WLAN_REFUSED) failed_answer("connecting", r);
            failed_to_join(WLAN_REFUSED);
        }
    }
}

int wlan_send(const void *data, uint32_t size)
{
    if (!wlan_up() || size > NET_FRAME || send_packet(data, size) != 0) return -1;
    sent++;
    return 0;
}

int wlan_receive(void *data, uint32_t room)
{
    if (packet_count == 0) return 0;
    uint32_t size = packets[packet_first].size;
    if (size > room) size = room;
    __builtin_memcpy(data, packets[packet_first].data, size);
    packet_first = (packet_first + 1) % PACKETS;
    packet_count--;
    return size;
}

// Until all networks have had their chance, it is worth waiting
static uint32_t public_state(void)
{
    if (state == NET_DOWN && ready && config.count && first_round) return NET_TRYING;
    return state;
}

int wlan_info(struct net_info *info)
{
    if (!ready) return -1;
    *info = (struct net_info){ .name = "Cypress 43455 (WLAN)", .phy_address = NET_WLAN };
    if (chip[4] == '6') __builtin_strcpy(info->name, "Synaptics 43456 (WLAN)");
    info->state    = public_state();
    info->sent     = sent;
    info->received = received;
    info->dropped  = dropped;
    if (state == NET_UP) {
        __builtin_memset(message.data, 0, 4);
        if (command(GET_RATE, 0, 4) == 0) info->speed = little32(message.data) / 2;
    }
    return 0;
}

static void read_config(void)
{
    char path[] = "c:\\dos\\etc\\wpa_supplicant.conf";
    int file;
    config.count = 0;
    config.country[0] = 0;
    while ((file = file_open(path, OPEN_READ)) < 0) {
        if (path[0] == 'a') return;
        path[0] = path[0] == 'z' ? 'a' : path[0] + 1;
    }
    int64_t size = file_read(file, piece, PIECE);
    file_close(file);
    if (size < 0) size = 0;
    wlan_read_config(&config, (const char *)piece, size);
    __builtin_memset(piece, 0, PIECE);
    log_start(LOG_NOTICE, "wlan");
    print(path);               print(": ");
    print_decimal(config.count); print(" networks, country ");
    print(config.country[0] ? config.country : "not set");
    log_end();
}

static int set_country(void)
{
    if (!config.country[0]) return 0;
    uint32_t n = put_name("country");
    uint8_t *p = message.data + n;
    __builtin_memset(p, 0, 12);
    __builtin_memcpy(p, config.country, 2);
    __builtin_memset(p + 4, 0xFF, 4);               // the chip chooses the version
    __builtin_memcpy(p + 8, config.country, 2);
    int r = command(SET_VARIABLE, FLAG_SET, n + 12);
    if (r == NO_ANSWER) return r;
    if (r != 0) failed_answer("setting the country", r);
    wait(50000);
    return 0;                        // works without it, too
}

int wlan_reconfigure(void)
{
    if (!ready) return ERR_NETWORK;
    while (scanning) {                  // the chip cannot do both
        keep_waiting();
        wlan_poll();
    }
    if (!ready) return ERR_NETWORK;
    // Without a network in the list nothing happens while we read
    config.count = 0;
    command(DO_LEAVE, FLAG_SET, 0);
    state    = NET_DOWN;
    error    = WLAN_OK;
    has_link = has_keys = 0;
    current  = 0;
    login_count = last_result = 0;
    __builtin_memset(&wpa, 0, sizeof wpa);
    __builtin_memset(told, 0, sizeof told);
    read_config();
    int r = set_country();
    if (r == NO_ANSWER) {
        chip_died("setting the country");
        return ERR_NETWORK;
    }
    next_try    = micros();
    first_round = 1;
    return 0;
}

int wlan_state(struct wlan_state *s)
{
    if (!ready) return ERR_NETWORK;
    __builtin_memset(s, 0, sizeof *s);
    s->state = public_state();
    if (config.count == 0) {
        s->error = WLAN_NO_CONFIG;
        return 0;
    }
    s->error = state == NET_UP ? WLAN_OK : error;
    const struct wlan_login *login = &config.networks[current];
    s->name_length = login->name_length;
    __builtin_memcpy(s->name, login->name, login->name_length);
    if (state == NET_UP) {
        __builtin_memset(message.data, 0, 12);
        if (command(GET_SIGNAL, 0, 12) == 0) s->signal = (int32_t)little32(message.data);
    }
    return 0;
}

// The first one from C: on. Drive A: forgets changes, so its own one only counts if there
// is no other, as with autoexec.bat
// All chips report this address, it is in the file with the settings. The right one
// is in the device tree, if the firmware of the Pi has loaded one
static const uint8_t placeholder[6] = { 0xB8, 0x27, 0xEB, 0x74, 0xF2, 0x6C };

static int find_address(uint8_t mac[6])
{
    int r = get_variable("cur_etheraddr", 6);
    if (r != 0) return r;
    __builtin_memcpy(mac, message.data, 6);
    int ours = device_tree_wlan(mac) == 0;
    if (!ours) {
        __builtin_memcpy(mac, message.data, 6);
        struct net_info info;
        if (__builtin_memcmp(mac, placeholder, 6) == 0 &&
            bios.net_device(0, &info) == 0 && info.mac_known) {
            // Better than the same for everybody: the one of the cable, marked as
            // changed
            __builtin_memcpy(mac, info.mac, 6);
            mac[0] |= 2;
            ours = 1;
        }
    }
    if (ours) {
        uint32_t n = put_name("cur_etheraddr");
        __builtin_memcpy(message.data + n, mac, 6);
        r = command(SET_VARIABLE, FLAG_SET, n + 6);
        if (r != 0) return r;
    }
    log_start(LOG_NOTICE, "wlan");
    print("address ");
    for (int i = 0; i < 6; i++) {
        if (i) print(":");
        print_digits(mac[i], 2);
    }
    log_end();
    return 0;
}

// ---- Start ----

// What the program has written into its own log, if it does not answer. Where that
// is, is in a table, and the address of the table at the end of the memory
static void show_log(void)
{
    uint8_t *p = check;
    uint32_t v[5], table;
    #define WORD(n) (p[4 * (n)] | p[4 * (n) + 1] << 8 | p[4 * (n) + 2] << 16 \
                     | (uint32_t)p[4 * (n) + 3] << 24)
    #define IN_RAM(a) ((a) >= RAM_START && (a) < RAM_START + ram_size - 64 && !((a) & 3))
    if (chip_copy(RAM_START + ram_size - 4, p, 4, 0) != 0) return;
    table = WORD(0);
    log_start(LOG_NOTICE, "wlan");
    print("end of the memory of the chip ");
    print_hex(table);
    log_end();
    if (!IN_RAM(table) || chip_copy(table, p, 24, 0) != 0) return;
    v[0] = WORD(0);
    uint32_t at = WORD(5);
    log_start(LOG_NOTICE, "wlan");
    print("state of the program ");    print_hex(v[0]);
    print(", log at ");                print_hex(at);
    log_end();
    if (!IN_RAM(at) || chip_copy(at, p, 20, 0) != 0) return;
    for (int i = 0; i < 5; i++) v[i] = WORD(i);
    uint32_t end = v[4], size = end < 1024 ? end : 1024;
    if (!IN_RAM(v[2]) || end > v[3] || v[3] > ram_size) return;
    uint32_t from = (v[2] + end - size) & ~3u;
    size = (v[2] + end - from + 3) & ~3u;
    if (chip_copy(from, p, size, 0) != 0) return;
    char text[2] = { 0, 0 };
    int length = 0;
    for (uint32_t i = 0; i < size; i++) {
        text[0] = p[i];
        if (p[i] >= ' ' && p[i] < 127) {
            if (length++ == 0) log_start(LOG_NOTICE, "wlan");
            print(text);
        }
        if ((p[i] == '\n' && length) || length == 200) {
            log_end();
            length = 0;
        }
    }
    log_end();
    #undef WORD
    #undef IN_RAM
}

// The program is in the memory. Let it run and prepare the queue. 0 = OK, otherwise
// the step that failed
static const char *run_program(uint32_t first)
{
    uint32_t v;
    uint8_t vector[4] = { first, first >> 8, first >> 16, first >> 24 };
    if (chip_write(sdio->base + EVENTS_CHIP, 0xFFFFFFFF) != 0 ||
        chip_copy(0, vector, 4, 1) != 0 ||
        core_restart(arm, ARM_HALT, 0, 0) != 0) return "starting the firmware";
    if (sdio_write(CHIP, CHIP_CLOCK, 0) != 0 ||
        get_clock(REQUEST_HT, HAVE_ALP | HAVE_HT) != 0) return "waiting for the clock";

    int clock = sdio_read(CHIP, CHIP_CLOCK);
    if (clock < 0 || sdio_write(CHIP, CHIP_CLOCK, clock | FORCE_HT) != 0 ||
        chip_write(sdio->base + DATA_TO_CHIP, OUR_VERSION) != 0 ||
        sdio_enable(QUEUE) != 0) return "opening the queue";
    if (chip_write(sdio->base + EVENTS_MASK, EVENTS_FOR_US) != 0 ||
        sdio_write(CHIP, WATERMARK, 8) != 0) return "setting up the queue";

    // Can the chip sleep and wake up by itself? Then it needs this, although we
    // never let it sleep
    if (chip_write(power->base + CONTROL_INDEX, 3) != 0 ||
        chip_read(power->base + CONTROL_VALUE, &v) != 0) return "asking about sleep";
    int r;
    if (v & 4) {
        int b = sdio_read(CHIP, WAKE_UP);
        r = b < 0 || sdio_write(CHIP, WAKE_UP, b | WAIT_FOR_HT) != 0 ||
            sdio_write(0, CARD_ABILITIES, KNOWS_CMD14) != 0 ||
            sdio_write(CHIP, CHIP_CLOCK, FORCE_HT) != 0;
    } else {
        r = sdio_write(CHIP, CHIP_CLOCK, clock);
    }
    return r ? "setting up sleep" : 0;
}

static void failed_answer(const char *what, int r)
{
    log_start(LOG_NOTICE, "wlan");
    print(what);
    print(" failed: ");
    if (r == NO_ANSWER) {
        print("no answer");
    } else {
        print("error -");
        print_decimal(-r);
    }
    log_end();
}

void wlan_start(void)
{
    if (!chip) return;
    if (prepare() != 0) {
        fail("preparing the chip");
        return;
    }
    log_start(LOG_NOTICE, "wlan");
    print_decimal(core_count);      print(" cores, memory ");
    print_decimal(ram_size >> 10);  print(" KB, revision of the SDIO core ");
    print_decimal(sdio->revision);
    log_end();

    uint32_t size, first;
    if (get_clock(REQUEST_ALP, 0) != 0) {
        fail("requesting the clock");
        return;
    }
    if ((first = load_program(&size)) == 0 || load_settings(size) != 0) return;
    log_start(LOG_NOTICE, "wlan");
    print("firmware loaded, ");  print_decimal(size);  print(" bytes");
    log_end();

    const char *step = run_program(first);
    if (step) {
        fail(step);
        show_log();
        return;
    }

    number  = 255;
    allowed = 0;
    request = 0;
    int r = get_variable("ver", 256);
    if (r != 0) {
        failed_answer("asking for the version", r);
        fail("receiving");
        show_log();
        return;
    }
    message.data[200] = 0;
    for (char *p = (char *)message.data; *p; p++)
        if (*p < ' ') *p = 0;
    log_start(LOG_NOTICE, "wlan");
    print((const char *)message.data);
    log_end();

    r = load_rules();
    if (r == 0) r = get_variable("clmload_status", 4);
    if (r != 0) {
        failed_answer("loading the radio rules", r);
        return;
    }
    if (message.data[0] | message.data[1]) {
        log_start(LOG_NOTICE, "wlan");
        print("the chip rejects the radio rules, status ");
        print_digits(message.data[0] | message.data[1] << 8, 4);
        log_end();
        return;
    }
    uint8_t mac[6];
    r = find_address(mac);
    if (r != 0) {
        failed_answer("setting the address", r);
        return;
    }
    __builtin_memcpy(our_address, mac, 6);
    read_config();
    r = set_country();
    if (r == 0) r = turn_on();
    if (r != 0) {
        failed_answer("turning on the radio", r);
        return;
    }
    ready = first_round = 1;
    log_text(LOG_NOTICE, "wlan", "radio rules loaded, ready");
    net_add_wlan(mac);
}
