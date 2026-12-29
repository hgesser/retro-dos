// Retro-DOS
// mmu.h: Speicherverwaltung und Daten-Cache

#pragma once
#include <stdint.h>

// Was für Speicher das ist
#define MMU_MEMORY 0    // RAM mit Cache, auch für Programme
#define MMU_CODE   1    // Kernel-Code, nur lesen und ausführen
#define MMU_SCREEN 2    // ohne Cache, der Prozessor darf Zugriffe bündeln
#define MMU_DEVICE 3    // Register: jeder Zugriff einzeln und der Reihe nach

// Puffer, auf die auch Geräte selbst zugreifen (DMA). Sie sehen unseren Cache
// nicht, darum liegen diese Variablen in eigenen Seiten vom Typ MMU_DEVICE
#define FOR_DEVICES(alignment) \
    __attribute__((aligned(alignment), section(".bss.devices")))

// Bereich eintragen, die Adressen bleiben dieselben. Die Grenzen müssen
// durch 4096 teilbar sein. Spätere Einträge ersetzen frühere
void mmu_map(uint64_t start, uint64_t end, int kind);

// Einschalten. Kernel-Code und FOR_DEVICES trägt es selbst ein. Was in keinem
// Bereich liegt, löst danach beim Zugriff eine Ausnahme aus
void mmu_start(void);

// Nach dem Laden eines Programms: Seine Befehle stehen erst im Daten-Cache,
// geholt werden sie über den Befehls-Cache
void mmu_code_loaded(uint64_t start, uint64_t size);
