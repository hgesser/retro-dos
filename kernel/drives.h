// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// drives.h: turn media into drives

#pragma once
#include "devices.h"

void ramdisk_init(void);        // A:, comes before all other devices
// All others: mount new media, forget missing ones. Also used at boot,
// bios.find_devices() must have run before
void drives_update(void);
// Where is the drive (0 = A:)? -1 = does not exist
int  drive_place(int drive, struct drive_place *place);
