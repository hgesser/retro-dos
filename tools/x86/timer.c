// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// timer.c: the timer chip 8253 of the PC with its three channels, ports 40h to 43h
// and 61h. Channel 0 is the clock (18.2 times a second), channel 2 the speaker
//
// The channels count 1193182 times a second, and here they follow the real time.
// But many programs measure how long a few instructions take and divide by the
// result. We would often be too fast for that and the result 0. So for short
// measurements an instruction takes at least as long as on a slow 80386: we wait
// until this time has passed.

#include "x86.h"

#define RATE  1193182
#define SHORT 20000             // instructions, longer measurements need no help
#define SPEED 4                 // instructions for one step of the counter

static struct channel {
    uint64_t start;             // when the counter was loaded
    uint64_t stopped;           // since when it has been standing still, 0 = runs
    uint32_t reload;            // 1 to 65536
    uint16_t latch;             // value kept for reading
    uint8_t  latched;           // bytes of it still to be read
    uint8_t  mode, access;      // access: 1 = low byte, 2 = high byte, 3 = both
    uint8_t  second_read, second_write, low;
} channels[3];

static uint64_t last_time = 0, last_instruction = 0;
static uint8_t  speaker = 0;    // the lower bits of port 61h

uint64_t timer_now(void)
{
    uint64_t counter, frequency;
    asm volatile("isb; mrs %0, cntvct_el0" : "=r"(counter));
    asm volatile("mrs %0, cntfrq_el0" : "=r"(frequency));
    return counter / frequency * RATE + counter % frequency * RATE / frequency;
}

// The time for an access to a port
static uint64_t access_time(void)
{
    uint64_t instruction = cpu_executed(), now = timer_now();
    uint64_t count = instruction - last_instruction;
    if (count <= SHORT)
        while (now - last_time < count / SPEED) now = timer_now();
    last_instruction = instruction;
    last_time = now;
    return now;
}

static uint64_t elapsed(const struct channel *c, uint64_t now)
{
    return (c->stopped ? c->stopped : now) - c->start;
}

static unsigned counter(const struct channel *c, uint64_t now)
{
    uint64_t steps = elapsed(c, now);
    if (c->mode == 3) steps *= 2;                       // square wave: in twos
    if (c->mode == 2 || c->mode == 3) steps %= c->reload;
    return (c->reload - steps) & 0xFFFF;
}

// The output of the channel. Mode 0 switches it on once at the end
static int output(const struct channel *c, uint64_t now)
{
    uint64_t steps = elapsed(c, now);
    if (c->mode == 3) return steps % c->reload < (c->reload + 1) / 2;
    if (c->mode == 2) return steps % c->reload != c->reload - 1;
    return steps >= c->reload;
}

static void load(int nr, unsigned value, uint64_t now)
{
    struct channel *c = &channels[nr];
    c->reload = value ? value : 0x10000;
    c->start  = now;
    if (c->stopped) c->stopped = now;
    // A program that starts the clock again expects the next tick a whole period
    // later
    if (nr == 0) bios_restart_tick(now);
}

static void keep(struct channel *c, uint64_t now)
{
    if (c->latched) return;
    c->latch   = counter(c, now);
    c->latched = c->access == 3 ? 2 : 1;
}

static unsigned read_channel(int nr, uint64_t now)
{
    struct channel *c = &channels[nr];
    unsigned value = c->latched ? c->latch : counter(c, now);
    int high = c->access == 2 || (c->access == 3 && c->second_read);
    if (c->access == 3) c->second_read = !c->second_read;
    if (c->latched) c->latched--;
    return high ? value >> 8 : value & 0xFF;
}

static void write_channel(int nr, unsigned value, uint64_t now)
{
    struct channel *c = &channels[nr];
    if (c->access == 1) {
        load(nr, value, now);
    } else if (c->access == 2) {
        load(nr, value << 8, now);
    } else {
        if (c->second_write) load(nr, value << 8 | c->low, now);
        else                 c->low = value;
        c->second_write = !c->second_write;
    }
}

static void command(unsigned value, uint64_t now)
{
    int nr = value >> 6, access = value >> 4 & 3;
    if (nr == 3) {                                      // several at once (8254)
        for (int i = 0; i < 3; i++)
            if (!(value & 0x20) && (value & 2 << i)) keep(&channels[i], now);
        return;
    }
    struct channel *c = &channels[nr];
    if (access == 0) {
        keep(c, now);
        return;
    }
    c->access = access;
    c->mode   = value >> 1 & 7;
    if (c->mode > 5) c->mode -= 4;
    c->latched = c->second_read = c->second_write = 0;
}

// Bit 0 of port 61h lets channel 2 run
static void write_speaker(unsigned value, uint64_t now)
{
    struct channel *c = &channels[2];
    speaker = value & 0x0F;
    if (!(value & 1)) {
        if (!c->stopped) c->stopped = now;
    } else if (c->stopped) {
        // Mode 0 goes on where it was, the others start from the beginning
        c->start   = c->mode == 0 ? c->start + (now - c->stopped) : now;
        c->stopped = 0;
    }
}

unsigned timer_in(unsigned port)
{
    uint64_t now = access_time();
    // The clock in memory must fit the counter: programs combine the two
    if (port == 0x40) bios_update_clock(now);
    if (port <= 0x42) return read_channel(port - 0x40, now);
    if (port == 0x43) return 0xFF;
    return speaker | (now / 18 & 1) << 4                // memory refresh
           | output(&channels[2], now) << 5;
}

void timer_out(unsigned port, unsigned value)
{
    uint64_t now = access_time();
    if (port <= 0x42)      write_channel(port - 0x40, value & 0xFF, now);
    else if (port == 0x43) command(value & 0xFF, now);
    else                   write_speaker(value, now);
}

void timer_init(uint64_t now)
{
    for (int i = 0; i < 3; i++) {
        channels[i].start  = now;
        channels[i].reload = 0x10000;
        channels[i].mode   = 3;
        channels[i].access = 3;
    }
    channels[2].stopped = now;
    last_time = now;
}
