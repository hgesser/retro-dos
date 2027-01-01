// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// reboot.c: start the computer again, maybe with another system
//
// The firmware starts from the beginning and decides what to load. We can leave it two
// notes that survive the reset: the number of a partition and the request to read
// tryboot.txt. It forgets both after reading them

#include "bdos.h"
#include "bios.h"
#include "log.h"
#include "mailbox.h"
#include "reboot.h"
#include "timer.h"

#define CORTEX_A76 0xD0B        // processor of the Pi 5

// Power management of the Pi 4. It only accepts values with the password
#define PM_BASE     0xFE100000UL
#define PM_REG(r)   (*(volatile uint32_t *)(PM_BASE + (r)))
#define PM_RSTC     PM_REG(0x1C)    // what happens when the watchdog runs out
#define PM_RSTS     PM_REG(0x20)    // survives the reset
#define PM_WDOG     PM_REG(0x24)    // time left, in units of 1/65536 second
#define PM_PASSWORD 0x5A000000u
#define RSTC_ACTION 0x30u
#define RSTC_RESET  0x20u           // reset everything
#define RSTS_PARTITION 0x555u       // the number, in every second bit

#define TAG_SET_REBOOT_FLAGS 0x00038064
#define TAG_NOTIFY_REBOOT    0x00030048

// On the Pi 5 the firmware in EL3 does it: type 0, then the number of the partition
#define PSCI_SYSTEM_RESET2 0xC4000012UL

// 1 = the firmware knows this tag
static int tell_firmware(uint32_t tag, uint32_t size, uint32_t value)
{
    unsigned n = 0;
    mbox[n++] = 0;
    mbox[n++] = 0;
    mbox[n++] = tag;
    mbox[n++] = size;
    mbox[n++] = 0;
    if (size) mbox[n++] = value;
    mbox[n++] = 0;
    mbox[0] = n * 4;
    return mbox_call() && mbox[4] >> 31;
}

static void watchdog_reset(uint32_t partition)
{
    uint32_t bits = 0;
    for (int i = 0; i < 6; i++) bits |= (partition >> i & 1) << 2 * i;
    PM_RSTS = PM_PASSWORD | (PM_RSTS & 0x00FFFFFF & ~RSTS_PARTITION) | bits;
    PM_WDOG = PM_PASSWORD | 10;
    PM_RSTC = PM_PASSWORD | (PM_RSTC & 0x00FFFFFF & ~RSTC_ACTION) | RSTC_RESET;
}

int system_restart(uint64_t partition, uint64_t flags)
{
    if (partition > RESTART_MAX || flags & ~(uint64_t)RESTART_TRYBOOT)
        return ERR_INVALID;
    if (flags & RESTART_TRYBOOT && !tell_firmware(TAG_SET_REBOOT_FLAGS, 4, 1))
        return ERR_NOT_FOUND;
    log_start(LOG_NOTICE, "system");
    print("restarting, partition ");
    print_decimal(partition);
    if (flags & RESTART_TRYBOOT) print(", tryboot");
    log_end();
    tell_firmware(TAG_NOTIFY_REBOOT, 0, 0);

    uint64_t processor;
    asm volatile("mrs %0, midr_el1" : "=r"(processor));
    if ((processor >> 4 & 0xFFF) == CORTEX_A76)
        firmware_call(PSCI_SYSTEM_RESET2, 0, partition, 0);
    else
        watchdog_reset(partition);
    wait(1000000);

    // Still here. The next restart should not read tryboot.txt by surprise
    if (flags & RESTART_TRYBOOT) tell_firmware(TAG_SET_REBOOT_FLAGS, 4, 0);
    log_text(LOG_WARN, "system", "the restart does not work");
    return ERR_DEVICE;
}
