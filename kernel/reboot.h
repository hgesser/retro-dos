// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// reboot.h: start the computer again, maybe with another system

#pragma once
#include <stdint.h>

// Function 130h: x0 = number of the partition to start from, 0 = the usual one, x1 =
// RESTART_... It only returns if something went wrong: ERR_INVALID = no such number,
// ERR_NOT_FOUND = the firmware does not know tryboot, ERR_DEVICE = nothing has happened.
// Both only count for the next start. Nobody closes the files of other programs
#define RESTART_TRYBOOT 1       // the firmware reads tryboot.txt instead of config.txt
#define RESTART_MAX     62      // 63 would tell the firmware to stay off

// ---- Only in the kernel ----

int system_restart(uint64_t partition, uint64_t flags);
