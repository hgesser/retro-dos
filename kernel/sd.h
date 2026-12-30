// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// sd.h: SD card on a controller following the SDHCI standard

#pragma once
#include <stdint.h>

#define SD_OK      0
#define SD_NO_CARD 1            // nobody answers
#define SD_ERROR   2            // card is there but does not cooperate

// Identify the card. base = address of the registers, clock = clock of the
// controller in Hz. Returns SD_OK, SD_NO_CARD or SD_ERROR
int sd_init(uintptr_t base, uint32_t clock);

int sd_present(void);           // does the identified card still answer?

// transfer one block of 512 bytes, 0 = OK
int sd_read(uint32_t block, void *buf);
int sd_write(uint32_t block, const void *buf);

// for debugging: last failed command and its status
extern uint32_t sd_failed_command, sd_failed_status;
