// Retro-DOS
// clock.h: Datum und Uhrzeit

#pragma once
#include <stdint.h>

void clock_init(void);                              // 01.01.2026, 00:00 Uhr
void clock_fat(uint16_t *date, uint16_t *time);     // jetzt, im FAT-Format
