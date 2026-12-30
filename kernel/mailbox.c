// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mailbox.c: questions and requests to the firmware

#include "bios.h"
#include "mailbox.h"
#include "mmu.h"
#include "timer.h"

#define REG(offset) (*(volatile uint32_t *)(mbox_base + (offset)))
#define MBOX_R_DATA REG(0x00)
#define MBOX_R_STAT REG(0x18)
#define MBOX_W_DATA REG(0x20)
#define MBOX_W_STAT REG(0x38)

// No answer takes this long. Without a limit a model we do not know well enough
// would stop here without any message
#define TIMEOUT 5000000

FOR_DEVICES(16) volatile uint32_t mbox[MBOX_WORDS];

static uintptr_t mbox_base;
static uint32_t  mbox_memory;

void mbox_init(uintptr_t base, uint32_t memory)
{
    mbox_base   = base;
    mbox_memory = memory;
}

int mbox_call(void)
{
    uint32_t msg = (uint32_t)(uintptr_t)mbox | mbox_memory | 8;
    uint64_t start = micros();

    while (MBOX_W_STAT & (1u << 31))
        if (micros() - start > TIMEOUT) return 0;
    asm volatile("dsb sy");
    MBOX_W_DATA = msg;

    for (;;) {
        while (MBOX_R_STAT & (1u << 30))    // empty: wait
            if (micros() - start > TIMEOUT) return 0;
        if (MBOX_R_DATA == msg)
            break;                          // our acknowledgement
    }
    asm volatile("dsb sy");

    return mbox[1] == 0x80000000;
}

uint32_t mbox_tag(uint32_t tag, uint32_t a, uint32_t b)
{
    mbox[0] = 8*4;
    mbox[1] = 0;
    mbox[2] = tag;
    mbox[3] = 8;
    mbox[4] = 0;
    mbox[5] = a;
    mbox[6] = b;
    mbox[7] = 0;
    return mbox_call() ? mbox[6] : 0;
}

// ---- For debugging ----

static void mbox_dump(void)
{
    for (uint32_t i = 0; i < mbox[0] / 4 && i < 36; i++) {
        print_hex(i);
        print(": ");
        print_hex(mbox[i]);
        print("\r\n");
    }
}

void mbox_test(void)
{
    mbox[0] = 7*4; // total size in bytes
    mbox[1] = 0; // request. After success this is 0x80000000
    mbox[2] = 0x00010002; // tag: "read board revision"
    mbox[3] = 4; // room for the answer in bytes
    mbox[4] = 0; // status of the tag
    mbox[5] = 0; // the answer ends up here
    mbox[6] = 0; // end of the list
    
    mbox_dump();
    mbox_call();
    mbox_dump();
}
