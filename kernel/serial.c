// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// serial.c: serial ports of type PL011

#include "console.h"
#include "cp437.h"
#include "serial.h"

#define BAUD 115200

static uintptr_t ports[SERIAL_PORTS];
static int       port_count = 0;

void serial_setup(uintptr_t base, uint32_t clock)
{
    UART_CR(base) = 0;          // turn the UART off
    UART_ICR(base) = 0x7FF;

    // The port divides its clock by 16 x baud rate, in steps of 1/64. With 48
    // MHz: 48,000,000 / (16 x 115,200) = 26.04 = 26 + 3/64
    uint32_t divisor = ((uint64_t)clock * 4 + BAUD / 2) / BAUD;
    UART_IBRD(base) = divisor >> 6;
    UART_FBRD(base) = divisor & 63;

    // 8 data bits, no parity, one stop bit, buffers on
    UART_LCRH(base) = 0x70;
    UART_CR(base) = UART_CR_ON;
}

void serial_add(uintptr_t base)
{
    if (port_count < SERIAL_PORTS) ports[port_count++] = base;
}

static void serial_send(uint8_t byte)
{
    for (int i = 0; i < port_count; i++) {
        while (UART_FR(ports[i]) & UART_FR_TX_FULL)
            ;                   // transmit buffer full: wait
        UART_DR(ports[i]) = byte;
    }
}

static void serial_unicode(uint32_t u)
{
    if (u < 0x80) {
        serial_send(u);
    } else if (u < 0x800) {
        serial_send(0xC0 | u >> 6);
        serial_send(0x80 | (u & 0x3F));
    } else {
        serial_send(0xE0 | u >> 12);
        serial_send(0x80 | (u >> 6 & 0x3F));
        serial_send(0x80 | (u & 0x3F));
    }
}

void serial_put(uint8_t c)
{
    // The terminal should execute these control characters, our screen shows
    // the others as symbols
    int control = c == '\a' || c == '\b' || c == '\t' || c == '\n'
                  || c == '\r' || c == 0x1B;
    serial_unicode(control ? c : console_unicode(c));
}

void serial_symbol(uint8_t c)
{
    serial_unicode(console_unicode(c));
}

static uint8_t serial_char;         // finished character
static int     serial_has_char = 0;

// Next byte from any port, -1 = none
static int next_byte(void)
{
    for (int i = 0; i < port_count; i++)
        if (!(UART_FR(ports[i]) & UART_FR_RX_EMPTY))
            return UART_DR(ports[i]) & 0xFF;
    return -1;
}

// Is a complete character waiting? Umlauts consist of two bytes, other
// characters of up to four. The first byte tells the length
int serial_ready(void)
{
    static uint32_t u;
    static int      missing = 0;    // this many bytes are still missing

    int byte;
    while (!serial_has_char && (byte = next_byte()) >= 0) {
        if ((byte & 0xC0) == 0x80) {            // continuation
            if (missing == 0) continue;         // without a start: throw it
                                                // away
            u = u << 6 | (byte & 0x3F);
            if (--missing > 0) continue;
            serial_char = cp437_from_unicode(u);
            if (serial_char == 0) serial_char = '?';
        } else if (byte >= 0xC0) {
            missing = byte >= 0xF0 ? 3 : byte >= 0xE0 ? 2 : 1;
            u = byte & (0x3F >> missing);
            continue;
        } else {
            missing = 0;
            serial_char = byte;
        }
        serial_has_char = 1;
    }
    return serial_has_char;
}

char serial_read(void)
{
    serial_has_char = 0;
    return serial_char;
}
