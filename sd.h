// Retro-DOS
// sd.h: SD-Karte an einem Controller nach dem SDHCI-Standard

#pragma once
#include <stdint.h>

#define SD_OK      0
#define SD_NO_CARD 1            // niemand antwortet
#define SD_ERROR   2            // Karte ist da, macht aber nicht mit

// Karte anmelden. base = Adresse der Register, clock = Takt des
// Controllers in Hz. Liefert SD_OK, SD_NO_CARD oder SD_ERROR
int sd_init(uintptr_t base, uint32_t clock);

int sd_present(void);           // antwortet die angemeldete Karte noch?

// einen Block mit 512 Bytes übertragen, 0 = in Ordnung
int sd_read(uint32_t block, void *buf);
int sd_write(uint32_t block, const void *buf);

// zur Fehlersuche: letzter fehlgeschlagener Befehl und sein Status
extern uint32_t sd_failed_command, sd_failed_status;
