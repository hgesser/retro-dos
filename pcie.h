// Retro-DOS
// pcie.h: PCI-Express im Raspberry Pi 4. Am Bus hängt nur ein Gerät,
// der USB-Controller VL805

#pragma once
#include <stdint.h>

#define PCIE_OK      0
#define PCIE_MISSING 1          // gibt es hier nicht (QEMU)
#define PCIE_NO_LINK 2          // das Gerät antwortet nicht

// Hier sieht der Prozessor die Register des Geräts
#define PCIE_WINDOW  0x600000000UL

// Bus einschalten und die Verbindung aufbauen
int pcie_init(void);
// Gerät einschalten, seine Register erscheinen dann bei PCIE_WINDOW
void pcie_enable_device(void);

// Konfiguration des Geräts, reg ist durch 4 teilbar
uint32_t pcie_read_config(uint32_t reg);
void     pcie_write_config(uint32_t reg, uint32_t value);

uint32_t pcie_status(void);     // zur Fehlersuche
