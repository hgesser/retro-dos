// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sdhci.h: registers of a controller following the SDHCI standard, as sd.c and
// sdio.c use them. Two to four registers of the standard are combined, because
// some controllers only tolerate 32-bit accesses

#pragma once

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
