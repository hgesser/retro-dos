// Retro-DOS
// pcie.h: PCI-Express im Raspberry Pi 4. Am Bus hängt nur ein Gerät,
// der USB-Controller VL805

#pragma once
#include <stdint.h>
#include "devices.h"

#define PCIE_OK      0
#define PCIE_MISSING 1          // gibt es hier nicht (QEMU)
#define PCIE_NO_LINK 2          // das Gerät antwortet nicht

// Hier sieht der Prozessor die Register des Geräts
#define PCIE_WINDOW  0x600000000UL

int pcie_present(void);         // 0 = QEMU, dort fehlt der Bus
// Bus einschalten und die Verbindung aufbauen
int pcie_init(void);
// Gerät einschalten, seine Register erscheinen dann bei PCIE_WINDOW
void pcie_enable_device(void);

#define PCIE_BUSES   2          // Bus 0 = die Brücke, Bus 1 = das Gerät

// Konfiguration lesen, reg ist durch 4 teilbar. Lauter Einsen = da ist nichts
uint32_t pcie_read_config(uint32_t bus, uint32_t device, uint32_t function,
                          uint32_t reg);

uint32_t pcie_status(void);     // zur Fehlersuche

// ---- pci.c ----

void pci_list(void);            // alle Geräte anzeigen
// Auskunft über das Gerät Nummer n in der Liste, ab 0. -1 = Ende
int  pci_device(uint32_t n, struct pci_info *info);
