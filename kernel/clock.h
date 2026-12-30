// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// clock.h: date and time

#pragma once
#include <stdint.h>
#include "bdos.h"

void clock_init(void);                              // 2026-01-01, 00:00
void clock_get(struct date_time *t);
int  clock_set_date(const struct date_time *t);     // 0 = OK,
int  clock_set_time(const struct date_time *t);     // otherwise ERR_INVALID
void clock_fat(uint16_t *date, uint16_t *time);     // now, in FAT format
