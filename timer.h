// Retro-DOS
// timer.h: kurze Zeiten messen und warten

#pragma once
#include <stdint.h>

uint64_t micros(void);          // Mikrosekunden seit dem Einschalten
void     wait(uint32_t us);     // so viele Mikrosekunden warten
