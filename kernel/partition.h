// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// partition.h: find the partitions of a medium

#pragma once
#include <stdint.h>

struct partition {
    uint32_t start;             // first block
    int      number;            // from 1 as in Linux, 0 = whole medium
    int      type;              // type according to the MBR, -1 = GPT
    int      efi;               // belongs to the firmware of a PC
};

// Find partitions, at most max. Returns their number or PART_...
#define PART_UNREADABLE -1      // device is missing or cannot be read
#define PART_NONE       -2      // no partition table
int partitions_find(int dev, struct partition *list, int max);

// Name the file system of a partition we cannot mount
const char *partition_system(int dev, const struct partition *p);
