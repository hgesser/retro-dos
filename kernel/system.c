// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// system.c: information about the computer, for pifetch

#include "bios.h"
#include "core.h"
#include "mailbox.h"
#include "memory.h"
#include "system.h"
#include "timer.h"

#define ON_CHIP 4               // cores of the BCM2711 and of the BCM2712

void system_info(struct system_info *info)
{
    uint64_t start, end, processor;
    struct screen_size size;

    *info = (struct system_info){ .cores = ON_CHIP, .cores_used = CORES };
    // Here the answer is the first value and not the second one
    mbox_tag(TAG_BOARD_REVISION, 0, 0);
    if (mbox[1] == 0x80000000) info->revision = mbox[5];
    info->clock_max = mbox_tag(TAG_CLOCK_MAX, CLOCK_ARM, 0);
    info->clock     = mbox_tag(TAG_CLOCK_MEASURED, CLOCK_ARM, 0);
    if (!info->clock) info->clock = mbox_tag(TAG_CLOCK_RATE, CLOCK_ARM, 0);
    info->temperature = mbox_tag(TAG_TEMPERATURE, 0, 0);

    asm volatile("mrs %0, midr_el1" : "=r"(processor));
    info->processor = processor;

    bios.free_memory(&start, &end);
    info->memory      = end > start ? end - start : 0;
    info->memory_used = memory_used();
    bios.screen_size(&size);
    info->width  = size.width;
    info->height = size.height;
    info->uptime = micros();
}
