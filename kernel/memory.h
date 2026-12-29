// Retro-DOS
// memory.h: Speicher, den Programme zusätzlich zu ihrem Platz anfordern

#pragma once
#include <stdint.h>

// Adresse eines freien Bereichs, durch 4096 teilbar. 0 = kein Platz
uint64_t memory_allocate(uint64_t bytes);
int      memory_free(uint64_t address);         // 0 = in Ordnung
void     memory_free_all(unsigned owner);       // alles eines Programms
