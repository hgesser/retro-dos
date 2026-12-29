// Retro-DOS
// drives.h: Datenträger zu Laufwerken machen

#pragma once

void ramdisk_init(void);        // A:, geht vor allen anderen Geräten
// Alle anderen Datenträger, bios.find_devices() muss schon gelaufen sein
void drives_init(void);
