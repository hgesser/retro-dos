// Retro-DOS
// clock.h: Datum und Uhrzeit

#pragma once
#include <stdint.h>
#include "bdos.h"

void clock_init(void);                              // 01.01.2026, 00:00 Uhr
void clock_get(struct date_time *t);
int  clock_set_date(const struct date_time *t);     // 0 = in Ordnung,
int  clock_set_time(const struct date_time *t);     // sonst ERR_INVALID
void clock_fat(uint16_t *date, uint16_t *time);     // jetzt, im FAT-Format
