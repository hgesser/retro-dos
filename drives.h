// Retro-DOS
// drives.h: Datenträger zu Laufwerken machen

#pragma once

void ramdisk_init(void);        // A:, geht vor allen anderen Geräten
// Alle anderen: neue Datenträger einbinden, fehlende vergessen. Gilt auch
// für den Start, bios.find_devices() muss dann schon gelaufen sein
void drives_update(void);
