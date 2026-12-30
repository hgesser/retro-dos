// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sd.c: SD card on a controller following the SDHCI standard, without
// interrupts and without DMA. The controller in the Pi 4 (EMMC2) only tolerates
// 32-bit accesses, so two to four registers of the standard are combined here

#include "sd.h"
#include "timer.h"

static uintptr_t base;
#define REG(offset) (*(volatile uint32_t *)(base + (offset)))

#define BLOCK_REG   0x04        // block size, number of blocks above it
#define ARGUMENT    0x08
#define COMMAND     0x0C        // transfer mode, command above it
#define RESPONSE    0x10
#define DATA        0x20
#define STATE       0x24
#define HOST        0x28        // bus width, voltage
#define CLOCK       0x2C        // clock, timeout, reset
#define EVENTS      0x30        // what happened, writing 1 clears it
#define EVENTS_ON   0x34        // which of them appear in EVENTS
#define SIGNALS_ON  0x38        // which of them raise an interrupt
#define HOST2       0x3C

// STATE
#define COMMAND_BUSY (1u << 0)
#define DATA_BUSY    (1u << 1)

// HOST
#define FOUR_BITS    (1u << 1)  // four data lines instead of one
#define POWER_3V3    (0xFu << 8)

// CLOCK
#define CLOCK_ON     (1u << 0)
#define CLOCK_STABLE (1u << 1)
#define CLOCK_TO_SD  (1u << 2)
#define TIMEOUT_MAX  (0xEu << 16)
#define RESET_ALL    (1u << 24)
#define RESET_LINES  (3u << 25) // command and data line

// EVENTS
#define COMMAND_DONE  (1u << 0)
#define TRANSFER_DONE (1u << 1)
#define WRITE_READY   (1u << 4)
#define READ_READY    (1u << 5)
#define ANY_ERROR     0xFFFF8000u

// Commands: number, expected response and checks, as COMMAND wants them
#define NO_ANSWER 0
#define R1   (2u << 16 | 1u << 19 | 1u << 20)   // 48 bits, CRC and number
#define R1B  (R1 | 1u << 16)                    // possibly busy afterwards
#define R2   (1u << 16 | 1u << 19)              // 136 bits
#define R3   (2u << 16)                         // 48 bits without checks
#define READ_DATA  (1u << 21 | 1u << 4)
#define WRITE_DATA (1u << 21)
#define CMD(n, flags) ((uint32_t)(n) << 24 | (flags))

#define GO_IDLE        CMD(0, NO_ANSWER)
#define ALL_SEND_CID   CMD(2, R2)
#define SEND_ADDRESS   CMD(3, R1)
#define SET_BUS_WIDTH  CMD(6, R1)               // after APP_COMMAND
#define SELECT_CARD    CMD(7, R1B)
#define SEND_IF_COND   CMD(8, R1)
#define SEND_STATUS    CMD(13, R1)
#define SET_BLOCK_SIZE CMD(16, R1)
#define READ_BLOCK     CMD(17, R1 | READ_DATA)
#define WRITE_BLOCK    CMD(24, R1 | WRITE_DATA)
#define SD_SEND_OCR    CMD(41, R3)              // after APP_COMMAND
#define APP_COMMAND    CMD(55, R1)

// Status of the card in response R1
#define CARD_ERRORS    0xFDF90000u
#define CARD_READY     (1u << 8)
#define CARD_STATE(r)  ((r) >> 9 & 15)
#define STATE_TRANSFER 4

static int      ready = 0;
static int      slow;           // clock for identification, at most 400 kHz
static int      by_block;       // SDHC/SDXC counts blocks, SDSC bytes
static uint32_t address;        // address of the card, in the upper 16 bits

uint32_t sd_failed_command, sd_failed_status;

// wait until the bits in mask have the value value, 0 = done
static int wait_for(uint32_t reg, uint32_t mask, uint32_t value, uint32_t us)
{
    uint64_t start = micros();
    while ((REG(reg) & mask) != value)
        if (micros() - start > us) return -1;
    return 0;
}

// With a slow clock the controller loses values that follow each other too
// quickly
static void set(uint32_t reg, uint32_t value)
{
    REG(reg) = value;
    if (slow) wait(10);
}

// ---- Commands ----

static int failed(uint32_t command, uint32_t status)
{
    sd_failed_command = command >> 24;
    sd_failed_status  = status;

    // Reset the lines, otherwise it accepts no more commands
    set(CLOCK, REG(CLOCK) | RESET_LINES);
    wait_for(CLOCK, RESET_LINES, 0, 100000);
    set(EVENTS, 0xFFFFFFFF);
    return -1;
}

// wait for an event, 0 = happened, -1 = error or too late
static int event(uint32_t command, uint32_t wanted, uint32_t us)
{
    uint64_t start = micros();
    for (;;) {
        uint32_t e = REG(EVENTS);
        if (e & ANY_ERROR) return failed(command, e);
        if (e & wanted) {
            set(EVENTS, wanted);
            return 0;
        }
        if (micros() - start > us) return failed(command, e);
    }
}

static int send(uint32_t command, uint32_t argument, uint32_t *answer)
{
    uint32_t busy = COMMAND_BUSY;
    if (command & (1u << 21) || (command & R1B) == R1B) busy |= DATA_BUSY;
    if (wait_for(STATE, busy, 0, 1000000) != 0)
        return failed(command, REG(STATE));

    set(EVENTS, 0xFFFFFFFF);
    set(ARGUMENT, argument);
    set(COMMAND, command);
    if (event(command, COMMAND_DONE, 100000) != 0) return -1;
    if (answer) *answer = REG(RESPONSE);
    if ((command & R1B) == R1B)
        return event(command, TRANSFER_DONE, 1000000);
    return 0;
}

static int send_app(uint32_t command, uint32_t argument, uint32_t *answer)
{
    if (send(APP_COMMAND, address, 0) != 0) return -1;
    return send(command, argument, answer);
}

// ---- Identification ----

static int set_clock(uint32_t clock, uint32_t wanted)
{
    // the divisor is 2 * n, rounded up so that it is never too fast
    uint32_t n = (clock + 2 * wanted - 1) / (2 * wanted);
    if (n > 1023) n = 1023;
    if (wait_for(STATE, COMMAND_BUSY | DATA_BUSY, 0, 100000) != 0) return -1;

    set(CLOCK, REG(CLOCK) & ~CLOCK_TO_SD);
    set(CLOCK, TIMEOUT_MAX | (n & 0xFF) << 8 | (n >> 8) << 6 | CLOCK_ON);
    if (wait_for(CLOCK, CLOCK_STABLE, CLOCK_STABLE, 100000) != 0) return -1;
    set(CLOCK, REG(CLOCK) | CLOCK_TO_SD);
    wait(2000);                     // the card needs 74 clock cycles first
    return 0;
}

int sd_init(uintptr_t registers, uint32_t clock)
{
    uint32_t r;
    base    = registers;
    ready   = 0;
    slow    = 1;
    address = 0;
    sd_failed_command = sd_failed_status = 0;

    set(CLOCK, RESET_ALL);
    if (wait_for(CLOCK, RESET_ALL, 0, 100000) != 0) return SD_ERROR;
    set(HOST2, 0);                  // signals with 3.3 volts
    set(HOST, POWER_3V3);
    wait(5000);
    set(SIGNALS_ON, 0);
    set(EVENTS_ON, 0xFFFFFFFF);
    if (set_clock(clock, 400000) != 0) return SD_ERROR;

    // Only cards from version 2 on know CMD8, they return the 0x1AA
    if (send(GO_IDLE, 0, 0) != 0) return SD_NO_CARD;
    int version2 = send(SEND_IF_COND, 0x1AA, &r) == 0;
    if (version2 && (r & 0xFFF) != 0x1AA) return SD_ERROR;

    // Waking up takes up to a second. Bit 30 in the question: we understand
    // SDHC, in the answer: the card is one
    uint64_t start = micros();
    for (int first = 1; ; first = 0) {
        if (send_app(SD_SEND_OCR, 0x00FF8000 | (version2 ? 1u << 30 : 0),
                     &r) != 0)
            return first && !version2 ? SD_NO_CARD : SD_ERROR;
        if (r & (1u << 31)) break;
        if (micros() - start > 1500000) return SD_ERROR;
        wait(10000);
    }
    by_block = r >> 30 & 1;

    if (send(ALL_SEND_CID, 0, 0) != 0) return SD_ERROR;
    if (send(SEND_ADDRESS, 0, &r) != 0) return SD_ERROR;
    address = r & 0xFFFF0000;

    // from now on it may go faster, every card can do 25 MHz
    if (set_clock(clock, 25000000) != 0) return SD_ERROR;
    slow = 0;
    if (send(SELECT_CARD, address, 0) != 0) return SD_ERROR;
    if (send_app(SET_BUS_WIDTH, 2, 0) != 0) return SD_ERROR;
    REG(HOST) |= FOUR_BITS;
    wait(10);
    if (send(SET_BLOCK_SIZE, 512, 0) != 0) return SD_ERROR;
    ready = 1;
    return SD_OK;
}

int sd_present(void)
{
    // A newly inserted card does not know the old address and stays silent
    for (int i = 0; ready && i < 2; i++)
        if (send(SEND_STATUS, address, 0) == 0) return 1;
    ready = 0;
    return 0;
}

// ---- Reading and writing ----

// An SD card is still writing when the data has already arrived. Wait until it
// is done, and check for errors while doing so
static int wait_card(void)
{
    uint64_t start = micros();
    uint32_t r;
    do {
        if (send(SEND_STATUS, address, &r) != 0) return -1;
        if (r & CARD_ERRORS) return failed(SEND_STATUS, r);
        if (r & CARD_READY && CARD_STATE(r) == STATE_TRANSFER) return 0;
    } while (micros() - start < 1000000);
    return failed(SEND_STATUS, r);
}

static int begin(uint32_t command, uint32_t block)
{
    uint32_t r;
    if (!by_block && block >= 1u << 23) return -1;  // does not fit into 32 bits
    REG(BLOCK_REG) = 1u << 16 | 512;
    if (send(command, by_block ? block : block * 512, &r) != 0) return -1;
    return r & CARD_ERRORS ? failed(command, r) : 0;
}

static int read_once(uint32_t block, uint8_t *p)
{
    if (begin(READ_BLOCK, block) != 0) return -1;
    if (event(READ_BLOCK, READ_READY, 1000000) != 0) return -1;
    for (int i = 0; i < 512; i += 4) {
        uint32_t v = REG(DATA);
        p[i]     = v;
        p[i + 1] = v >> 8;
        p[i + 2] = v >> 16;
        p[i + 3] = v >> 24;
    }
    return event(READ_BLOCK, TRANSFER_DONE, 1000000);
}

static int write_once(uint32_t block, const uint8_t *p)
{
    if (begin(WRITE_BLOCK, block) != 0) return -1;
    if (event(WRITE_BLOCK, WRITE_READY, 1000000) != 0) return -1;
    for (int i = 0; i < 512; i += 4)
        REG(DATA) = p[i] | p[i + 1] << 8 | p[i + 2] << 16
                    | (uint32_t)p[i + 3] << 24;
    if (event(WRITE_BLOCK, TRANSFER_DONE, 1000000) != 0) return -1;
    return wait_card();
}

#define TRIES 3

int sd_read(uint32_t block, void *buf)
{
    for (int i = 0; ready && i < TRIES; i++) {
        if (read_once(block, buf) == 0) return 0;
        wait_card();
    }
    return -1;
}

int sd_write(uint32_t block, const void *buf)
{
    for (int i = 0; ready && i < TRIES; i++) {
        if (write_once(block, buf) == 0) return 0;
        wait_card();
    }
    return -1;
}
