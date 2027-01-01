// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sdio.c: a device that is not a memory card, see sdio.h. Without interrupts and without
// DMA, as in sd.c

#include "sdio.h"
#include "sdhci.h"
#include "timer.h"

static uintptr_t base;
static uint32_t  address;       // of the device, in the upper 16 bits
static int       functions;
static uint16_t  block_sizes[8];

uint32_t sdio_failed_command, sdio_failed_argument, sdio_failed_status;
int      sdio_has_failed;
const char *sdio_step;
uint32_t sdio_ocr;

#define GO_IDLE        CMD(0, NO_ANSWER)
#define SEND_ADDRESS   CMD(3, R1)
#define IO_SEND_OCR    CMD(5, R3)
#define SELECT_DEVICE  CMD(7, R1B)
#define IO_DIRECT      CMD(52, R1)              // one register
#define IO_EXTENDED    CMD(53, R1)              // several, with READ_DATA or WRITE_DATA

#define MANY_BLOCKS    (1u << 5 | 1u << 1)      // the number is in BLOCK_REG

// Argument of IO_DIRECT and IO_EXTENDED
#define IO_WRITE       (1u << 31)
#define IO_FUNCTION(f) ((uint32_t)(f) << 28)
#define IO_BLOCKS      (1u << 27)               // count blocks, not bytes
#define IO_NEXT        (1u << 26)               // every byte has an address of its own
#define IO_ADDRESS(a)  (((a) & 0x1FFFF) << 9)
#define IO_ERRORS      0xCB00u                  // in the answer

// Answer to IO_SEND_OCR
#define OCR_READY      (1u << 31)
#define OCR_FUNCTIONS(r) ((r) >> 28 & 7)
#define OCR_3V3        (3u << 20)               // 3.2 to 3.4 volts

// Registers of function 0
#define FUNCTION_ENABLE 0x02                    // one bit per function
#define FUNCTION_READY  0x03
#define BUS_INTERFACE   0x07
#define   BUS_FOUR_BITS   2
#define BLOCK_SIZE_LOW(f) (0x100u * (f) + 0x10)

static uint32_t get(uint32_t reg)
{
    return *(volatile uint32_t *)(base + reg);
}

// The older controller of the Pi 4 loses values that follow each other too quickly
static void set(uint32_t reg, uint32_t value)
{
    *(volatile uint32_t *)(base + reg) = value;
    wait(reg == DATA ? 0 : address ? 2 : 10);
}

static int wait_for(uint32_t reg, uint32_t mask, uint32_t value, uint32_t us)
{
    uint64_t start = micros();
    while ((get(reg) & mask) != value)
        if (micros() - start > us) return -1;
    return 0;
}

// ---- Commands ----

static int failed(uint32_t command, uint32_t argument, uint32_t status)
{
    sdio_failed_command  = command >> 24;
    sdio_failed_argument = argument;
    sdio_failed_status   = status;
    sdio_has_failed      = 1;

    // Reset the lines, otherwise it accepts no more commands
    set(CLOCK, get(CLOCK) | RESET_LINES);
    wait_for(CLOCK, RESET_LINES, 0, 100000);
    set(EVENTS, 0xFFFFFFFF);
    return -1;
}

static int event(uint32_t command, uint32_t argument, uint32_t wanted, uint32_t us)
{
    uint64_t start = micros();
    for (;;) {
        uint32_t e = get(EVENTS);
        if (e & ANY_ERROR) return failed(command, argument, e);
        if (e & wanted) {
            set(EVENTS, wanted);
            return 0;
        }
        if (micros() - start > us) return failed(command, argument, e);
    }
}

static int send(uint32_t command, uint32_t argument, uint32_t *answer)
{
    uint32_t busy = COMMAND_BUSY;
    if (command & (1u << 21) || (command & R1B) == R1B) busy |= DATA_BUSY;
    if (wait_for(STATE, busy, 0, 100000) != 0)
        return failed(command, argument, get(STATE));

    set(EVENTS, 0xFFFFFFFF);
    set(ARGUMENT, argument);
    set(COMMAND, command);
    if (event(command, argument, COMMAND_DONE, 100000) != 0) return -1;
    if (answer) *answer = get(RESPONSE);
    if ((command & R1B) != R1B) return 0;
    // The older controller does not always tell the end of a pause that was not there.
    // Without an error and with free lines there is nothing to wait for
    if (event(command, argument, TRANSFER_DONE, 1000000) == 0) return 0;
    return sdio_failed_status & ANY_ERROR || get(STATE) & DATA_BUSY ? -1 : 0;
}

// ---- Registers of the device ----

static int direct(uint32_t argument)
{
    uint32_t r;
    if (send(IO_DIRECT, argument, &r) != 0) return -1;
    return r & IO_ERRORS ? failed(IO_DIRECT, argument, r) : (int)(r & 0xFF);
}

int sdio_read(int function, uint32_t at)
{
    return direct(IO_FUNCTION(function) | IO_ADDRESS(at));
}

int sdio_write(int function, uint32_t at, uint8_t value)
{
    return direct(IO_WRITE | IO_FUNCTION(function) | IO_ADDRESS(at) | value) < 0 ? -1 : 0;
}

static int set_bits(int function, uint32_t at, uint8_t bits)
{
    int v = sdio_read(function, at);
    return v < 0 ? -1 : sdio_write(function, at, v | bits);
}

int sdio_enable(int function)
{
    if (set_bits(0, FUNCTION_ENABLE, 1 << function) != 0) return -1;
    uint64_t start = micros();
    for (;;) {
        int v = sdio_read(0, FUNCTION_READY);
        if (v < 0) return -1;
        if (v >> function & 1) return 0;
        if (micros() - start > 500000) return -1;
        wait(1000);
    }
}

int sdio_disable(int function)
{
    int v = sdio_read(0, FUNCTION_ENABLE);
    return v < 0 ? -1 : sdio_write(0, FUNCTION_ENABLE, v & ~(1 << function));
}

int sdio_block_size(int function, uint32_t size)
{
    if (sdio_write(0, BLOCK_SIZE_LOW(function), size) != 0) return -1;
    if (sdio_write(0, BLOCK_SIZE_LOW(function) + 1, size >> 8) != 0) return -1;
    block_sizes[function] = size;
    return 0;
}

// One command: several whole blocks, or up to one block whose size is counted in
// bytes. Returns how many bytes it has transferred, -1 = error
static int transfer(uint32_t argument, uint32_t at, uint8_t *p, uint32_t size,
                    uint32_t block)
{
    int writing = argument >> 31;
    uint32_t r, blocks = 1, command = IO_EXTENDED | (writing ? WRITE_DATA : READ_DATA);
    argument |= IO_ADDRESS(at);
    if (size > block) {
        blocks = size / block;
        if (blocks > 511) blocks = 511;
        command  |= MANY_BLOCKS;
        argument |= IO_BLOCKS | blocks;
    } else {
        block = size;
        argument |= size & 511;                 // 0 = 512
    }

    set(BLOCK_REG, blocks << 16 | block);
    if (send(command, argument, &r) != 0) return -1;
    if (r & IO_ERRORS) return failed(command, argument, r);
    for (uint32_t n = 0; n < blocks; n++) {
        if (event(command, argument, writing ? WRITE_READY : READ_READY, 1000000) != 0)
            return -1;
        for (uint32_t i = 0; i < block; i += 4, p += 4) {
            if (writing) {
                set(DATA, p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24);
            } else {
                uint32_t v = get(DATA);
                p[0] = v;
                p[1] = v >> 8;
                p[2] = v >> 16;
                p[3] = v >> 24;
            }
        }
    }
    if (event(command, argument, TRANSFER_DONE, 1000000) != 0) return -1;
    return blocks * block;
}

static int transfer_all(int function, uint32_t flags, uint32_t at, uint8_t *p,
                        uint32_t size)
{
    uint32_t block = block_sizes[function];
    if (size % 4 || !block) return -1;
    while (size > 0) {
        int done = transfer(flags | IO_FUNCTION(function), at, p, size, block);
        if (done < 0) return -1;
        if (flags & IO_NEXT) at += done;
        p    += done;
        size -= done;
    }
    return 0;
}

int sdio_read_data(int function, uint32_t at, void *data, uint32_t size)
{
    return transfer_all(function, IO_NEXT, at, data, size);
}

int sdio_write_data(int function, uint32_t at, const void *data, uint32_t size)
{
    return transfer_all(function, IO_NEXT | IO_WRITE, at, (uint8_t *)data, size);
}

int sdio_read_queue(int function, uint32_t at, void *data, uint32_t size)
{
    return transfer_all(function, 0, at, data, size);
}

// ---- Identification ----

static int set_clock(uint32_t clock, uint32_t wanted)
{
    // the divisor is 2 * n, rounded up so that it is never too fast
    uint32_t n = (clock + 2 * wanted - 1) / (2 * wanted);
    if (n > 1023) n = 1023;
    // After a reset the older controller is busy until it has a clock
    if (get(CLOCK) & CLOCK_TO_SD &&
        wait_for(STATE, COMMAND_BUSY | DATA_BUSY, 0, 100000) != 0) return -1;

    set(CLOCK, get(CLOCK) & ~CLOCK_TO_SD);
    set(CLOCK, TIMEOUT_MAX | (n & 0xFF) << 8 | (n >> 8) << 6 | CLOCK_ON);
    if (wait_for(CLOCK, CLOCK_STABLE, CLOCK_STABLE, 100000) != 0) return -1;
    set(CLOCK, get(CLOCK) | CLOCK_TO_SD);
    wait(2000);
    return 0;
}

int sdio_init(uintptr_t registers, uint32_t clock)
{
    uint32_t r;
    base      = registers;
    address   = 0;
    functions = 0;
    sdio_failed_command = sdio_failed_argument = sdio_failed_status = 0;
    sdio_has_failed = 0;
    sdio_ocr = 0;

    sdio_step = "reset";
    set(CLOCK, RESET_ALL);
    if (wait_for(CLOCK, RESET_ALL, 0, 100000) != 0) return SDIO_ERROR;
    set(HOST2, 0);                  // signals with 3.3 volts
    set(HOST, POWER_3V3);
    wait(5000);
    set(SIGNALS_ON, 0);
    set(EVENTS_ON, 0xFFFFFFFF);
    sdio_step = "slow clock";
    if (set_clock(clock, 400000) != 0) return SDIO_ERROR;

    // Without a voltage it is only a question, and the answer already tells the
    // number of functions. A memory card would not answer
    if (get(STATE) & (COMMAND_BUSY | DATA_BUSY)) {
        set(CLOCK, get(CLOCK) | RESET_LINES);
        if (wait_for(CLOCK, RESET_LINES, 0, 100000) != 0) return SDIO_ERROR;
    }

    sdio_step = "first command";
    if (send(GO_IDLE, 0, 0) != 0) return SDIO_ERROR;
    sdio_step = "question";
    int tries = 5;
    while (send(IO_SEND_OCR, 0, &r) != 0) {
        if (--tries == 0) return SDIO_NOTHING;
        wait(20000);
    }
    sdio_step = "voltage";
    uint64_t start = micros();
    do {
        if (send(IO_SEND_OCR, OCR_3V3, &r) != 0) return SDIO_ERROR;
        sdio_ocr = r;
        if (r & OCR_READY) break;
        wait(10000);
    } while (micros() - start < 1000000);
    if (!(r & OCR_READY)) return SDIO_ERROR;
    functions = OCR_FUNCTIONS(r);

    sdio_step = "address";
    if (send(SEND_ADDRESS, 0, &r) != 0) return SDIO_ERROR;
    uint32_t its_address = r & 0xFFFF0000;
    sdio_step = "selection";
    if (send(SELECT_DEVICE, its_address, 0) != 0) return SDIO_ERROR;
    sdio_step = "fast clock";
    if (set_clock(clock, 25000000) != 0) return SDIO_ERROR;
    address = its_address;

    sdio_step = "four lines";
    if (set_bits(0, BUS_INTERFACE, BUS_FOUR_BITS) != 0) return SDIO_ERROR;
    set(HOST, get(HOST) | FOUR_BITS);
    return SDIO_OK;
}

int sdio_functions(void)
{
    return functions;
}
