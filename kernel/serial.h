// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// serial.h: serial ports of type PL011. All Pi models have this type, only the
// addresses and clocks differ. UTF-8 outside, CP437 inside

#pragma once
#include <stdint.h>

// Registers of a PL011
#define UART_REG(base, offset) (*(volatile uint32_t *)((base) + (offset)))
#define UART_DR(base)   UART_REG(base, 0x00)    // data
#define UART_FR(base)   UART_REG(base, 0x18)    // state
#define UART_IBRD(base) UART_REG(base, 0x24)    // baud rate, integer part
#define UART_FBRD(base) UART_REG(base, 0x28)    // and fraction in 1/64
#define UART_LCRH(base) UART_REG(base, 0x2C)    // data format and buffers
#define UART_CR(base)   UART_REG(base, 0x30)    // on/off
#define UART_ICR(base)  UART_REG(base, 0x44)    // clear interrupts

#define UART_FR_BUSY     (1u << 3)      // still sending
#define UART_FR_RX_EMPTY (1u << 4)
#define UART_FR_TX_FULL  (1u << 5)
#define UART_CR_ON       0x301u         // UART, transmit and receive

// Set 115200 baud, 8 data bits, no parity. clock = clock of the port in Hz
void serial_setup(uintptr_t base, uint32_t clock);

// From now on use this port, too. Output goes to all ports, input may come from
// any of them
#define SERIAL_PORTS 2
void serial_add(uintptr_t base);

void serial_put(uint8_t c);         // execute control characters
void serial_symbol(uint8_t c);      // print the symbol, also for \r, \n and so on
int  serial_ready(void);            // 1 = a complete character is waiting
char serial_read(void);             // fetch it, only after serial_ready
