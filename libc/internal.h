// Retro-DOS, C-Bibliothek
// internal.h: was sich die Dateien der Bibliothek teilen

#pragma once
#include <stdint.h>
#include "bdos.h"

int  __set_errno(int64_t error);    // BDOS-Fehler übersetzen, liefert -1
void __heap_init(char *start, char *end);
void __stdio_close(void);           // beim Programmende
void __clock_init(void);

// Gleitkommazahlen, siehe float.c
#define FLOAT_DIGITS 820
int  __float_digits(double x, char *digits, int *exponent);
int  __round_digits(char *digits, int len, int count, int *exponent);
