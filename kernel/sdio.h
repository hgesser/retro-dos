// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sdio.h: a device on a controller following the SDHCI standard that is not a memory
// card. On the Raspberry Pi this is the WLAN chip. It has up to seven functions, and
// each one has registers of its own. Function 0 describes the device

#pragma once
#include <stdint.h>

#define SDIO_OK      0
#define SDIO_NOTHING 1          // nobody answers
#define SDIO_ERROR   2          // somebody is there but does not cooperate

// Identify the device and set four data lines and 25 MHz. base = address of the
// registers, clock = clock of the controller in Hz, better too high than too low. The
// device must have just been turned on
int sdio_init(uintptr_t base, uint32_t clock);
int sdio_functions(void);       // how many it has besides function 0

// One register. The result of reading is the value or -1, of writing 0 or -1
int sdio_read(int function, uint32_t address);
int sdio_write(int function, uint32_t address, uint8_t value);
int sdio_enable(int function);  // 0 = OK
int sdio_disable(int function);
int sdio_block_size(int function, uint32_t size);

// Several registers that follow each other, through the data lines. First call
// sdio_block_size() for this function. size = a multiple of 4. 0 = OK
int sdio_read_data(int function, uint32_t address, void *data, uint32_t size);
int sdio_write_data(int function, uint32_t address, const void *data, uint32_t size);
// The same register again and again, everything that waits behind it
int sdio_read_queue(int function, uint32_t address, void *data, uint32_t size);

// for debugging: last failed command, its argument and its status
extern uint32_t sdio_failed_command, sdio_failed_argument, sdio_failed_status;
extern int      sdio_has_failed;        // 1 = these three mean something
extern const char *sdio_step;           // what sdio_init() was doing
extern uint32_t sdio_ocr;               // last answer about voltages and functions
