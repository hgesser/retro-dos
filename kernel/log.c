// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// log.c: messages of the kernel, directly or into the buffer for dmesg

#include "bdos.h"
#include "bios.h"
#include "bios_common.h"
#include "core.h"
#include "log.h"
#include "serial.h"
#include "timer.h"

// While a program is running, everything has to wait
static int later = 0;
static int only_buffer = 0;         // see log_only_buffer()

// ---- Buffer ----

// A ring. It is large, so it is not in the area of the kernel, and nobody clears it
static struct log_entry entries[LOG_ENTRIES]
    __attribute__((aligned(8), section(".bss.network")));
static uint8_t  waiting[LOG_ENTRIES];           // not shown yet
static uint64_t count = 0;                      // there have been this many
static struct log_entry *open = 0;              // print() writes into this one
static int      length;                         // of its text
static int      silent;                         // only for dmesg

static void send(const char *s)
{
    while (*s) serial_put(*s++);
}

static void show(const char *s)
{
    while (*s) common_screen_put(*s++);
}

static void send_number(uint32_t v, int digits, char fill)
{
    uint32_t place = 1;
    while (--digits > 0 || v / place >= 10) place *= 10;
    for (; place > 0; place /= 10) {
        if (v >= place || place == 1) fill = '0';
        serial_put(v >= place ? '0' + v / place % 10 : fill);
    }
}

// Start of a line on the serial ports: [    1.234567] usb:
static void send_header(const struct log_entry *e)
{
    serial_put('[');
    send_number(e->time / 1000000, 5, ' ');
    serial_put('.');
    send_number(e->time % 1000000, 6, '0');
    send("] ");
    send(e->subsystem);
    send(": ");
}

static void show_entry(const struct log_entry *e)
{
    if (e->level == LOG_NOTICE) return;
    show(e->subsystem);
    show(": ");
    show(e->text);
    show("\r\n");
}

void log_start(int level, const char *subsystem)
{
    log_end();                          // in case someone has forgotten it
    int place = count % LOG_ENTRIES;
    open = &entries[place];
    *open = (struct log_entry){ .time = micros(), .level = level };
    for (unsigned i = 0; subsystem[i] && i < sizeof open->subsystem - 1; i++)
        open->subsystem[i] = subsystem[i];
    length = 0;
    // On core 0 a program is running while another core has something to tell
    silent = only_buffer;
    waiting[place] = !silent && (later || core_number() != 0);
    count++;
    if (!silent && !waiting[place]) send_header(open);
}

void log_only_buffer(int on)
{
    only_buffer = on;
}

void log_raise(int level)
{
    if (open && level > (int)open->level) open->level = level;
}

void log_end(void)
{
    if (!open) return;
    if (!silent && !waiting[open - entries]) {
        send("\r\n");
        show_entry(open);
    }
    open = 0;
}

void log_text(int level, const char *subsystem, const char *text)
{
    log_start(level, subsystem);
    print(text);
    log_end();
}

int64_t log_read(uint64_t number, struct log_entry *entry)
{
    if (count > LOG_ENTRIES && number < count - LOG_ENTRIES)
        number = count - LOG_ENTRIES;
    if (number >= count) return ERR_NOT_FOUND;
    *entry = entries[number % LOG_ENTRIES];
    return number + 1;
}

// ---- Output ----

// Text outside the log that has to wait
static char collected[2048];
static int  collected_length = 0;

static void put(char c)
{
    if (open) {
        if (length < (int)sizeof open->text - 1) open->text[length++] = c;
        if (!silent && !waiting[open - entries]) serial_put(c);
    } else if (!later) {
        bios.conout(c);
    } else if (collected_length < (int)sizeof collected) {
        collected[collected_length++] = c;
    }
}

void print(const char *s)
{
    while (*s) put(*s++);
}

void print_hex(uint32_t v)
{
    for (int shift = 28; shift >= 0; shift -= 4)
        put("0123456789ABCDEF"[(v >> shift) & 0xF]);
}

void print_digits(uint32_t v, int digits)
{
    while (digits-- > 0)
        put("0123456789abcdef"[v >> (4 * digits) & 0xF]);
}

void print_decimal(uint32_t v)
{
    if (v >= 10) print_decimal(v / 10);
    put('0' + v % 10);
}

void print_later(int on)
{
    later = on;
}

int print_waiting(void)
{
    int result = collected_length > 0 ? WAITING_SCREEN : 0;
    for (int i = 0; i < LOG_ENTRIES && result != WAITING_SCREEN; i++)
        if (waiting[i])
            result = entries[i].level == LOG_NOTICE ? WAITING_SERIAL
                                                    : WAITING_SCREEN;
    return result;
}

void print_collected(void)
{
    uint64_t n = count > LOG_ENTRIES ? count - LOG_ENTRIES : 0;
    for (; n < count; n++) {
        int place = n % LOG_ENTRIES;
        if (!waiting[place]) continue;
        waiting[place] = 0;
        send_header(&entries[place]);
        send(entries[place].text);
        send("\r\n");
        show_entry(&entries[place]);
    }
    for (int i = 0; i < collected_length; i++) bios.conout(collected[i]);
    collected_length = 0;
}

void print_collected_serial(void)
{
    static uint16_t cells[80 * 30];             // characters and colors
    int place = bios.read_text(cells);
    send("\r\x1b[K");
    print_collected();
    for (int i = 0; i < (place & 0xFF); i++)
        serial_put(cells[(place >> 8) * 80 + i]);
}

void print_now(void)
{
    log_end();
    later = 0;
}
