// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// mmu.c: memory management and data cache
//
// Retro-DOS does not need the MMU to translate addresses. But without it the
// processor takes all memory for device registers, for which the cache is
// forbidden. So the tables only say for each area what is there.
//
// A table has 512 entries. In the first one (level 1) each stands for 1 GB, in
// level 2 for 2 MB and in level 3 for 4 KB. An entry either describes the whole
// block or refers to a table of the next level

#include "bios.h"
#include "core.h"
#include "log.h"
#include "memory.h"
#include "mmu.h"

#define PAGE       4096UL
#define TABLES     10

#define VALID      (1UL << 0)
#define TABLE      (1UL << 1)       // reference, in level 3: page
#define ATTR(n)    ((uint64_t)(n) << 2)     // number in MAIR
#define FOR_ALL    (1UL << 6)       // programs (EL0) may access it, too
#define READ_ONLY  (1UL << 7)
#define SHARED     (3UL << 8)
#define USED       (1UL << 10)      // otherwise it reports the first access
#define NO_EXEC    (3UL << 53)      // neither kernel nor programs
#define NO_EXEC_KERNEL (1UL << 53)

#define ADDRESS    0x0000FFFFFFFFF000UL

// Types of memory: 0 = registers, 1 = no cache, 2 = with cache
#define MAIR 0xFF4400UL

static const uint64_t kinds[] = {
    [MMU_MEMORY] = ATTR(2) | SHARED | FOR_ALL | NO_EXEC_KERNEL,
    [MMU_CODE]   = ATTR(2) | SHARED | FOR_ALL | READ_ONLY,
    [MMU_SCREEN] = ATTR(1) | SHARED | NO_EXEC,
    [MMU_DEVICE] = ATTR(0) | NO_EXEC,
};

static uint64_t tables[TABLES][512] __attribute__((aligned(4096)));
static int      tables_used = 1;            // the first one is level 1

extern char __code_start[], __code_end[];   // from linker.ld
extern char __devices_start[], __devices_end[];

// Table below this entry. If the entry has described a whole block so far, the
// new table says the same at first. size = size of its blocks
static uint64_t *table_below(uint64_t *entry, uint64_t size)
{
    if ((*entry & (VALID | TABLE)) == (VALID | TABLE))
        return (uint64_t *)(*entry & ADDRESS);
    if (tables_used == TABLES) {
        log_text(LOG_CRIT, "memory", "not enough tables for the MMU");
        for (;;) asm volatile("wfe");
    }
    uint64_t *t = tables[tables_used++];
    if (*entry & VALID)
        for (uint64_t i = 0; i < 512; i++)
            t[i] = (*entry + i * size) | (size == PAGE ? TABLE : 0);
    *entry = (uint64_t)t | VALID | TABLE;
    return t;
}

void mmu_map(uint64_t start, uint64_t end, int kind)
{
    while (start < end) {
        uint64_t *t = tables[0], size = 1UL << 30;
        // Find the largest block that fits here
        while (size > PAGE && (start % size != 0 || end - start < size)) {
            t = table_below(&t[start / size % 512], size / 512);
            size /= 512;
        }
        // If there was a finer table here, it is no longer needed
        t[start / size % 512] = start | kinds[kind] | USED | VALID
                                | (size == PAGE ? TABLE : 0);
        start += size;
    }
}

// Declare everything in the data caches invalid without writing it. Up to here
// everything bypassed them, so at most they hold old data. The processor tells
// how large they are. keep = 1: write changed data to memory first, because it
// belongs to someone else
static void forget_caches(int keep)
{
    uint64_t levels;
    asm volatile("mrs %0, clidr_el1" : "=r"(levels));
    for (uint64_t level = 0; level < (levels >> 24 & 7); level++) {
        if ((levels >> level * 3 & 7) < 2) continue;    // only for instructions
        uint64_t shape;
        asm volatile("msr csselr_el1, %1; isb; mrs %0, ccsidr_el1"
                     : "=r"(shape) : "r"(level << 1));
        uint32_t line_bits = (shape & 7) + 4;
        uint32_t last_way  = shape >> 3 & 0x3FF;
        uint32_t last_set  = shape >> 13 & 0x7FFF;
        uint32_t way_shift = last_way ? __builtin_clz(last_way) : 0;
        for (uint64_t way = 0; way <= last_way; way++)
            for (uint64_t set = 0; set <= last_set; set++) {
                uint64_t line = way << way_shift | set << line_bits | level << 1;
                if (keep) asm volatile("dc cisw, %0" : : "r"(line));
                else      asm volatile("dc isw, %0"  : : "r"(line));
            }
    }
    asm volatile("dsb sy; isb");
}

void mmu_start(int keep)
{
    mmu_map((uint64_t)__code_start, (uint64_t)__code_end, MMU_CODE);
    mmu_map((uint64_t)__devices_start, (uint64_t)__devices_end, MMU_DEVICE);

    // 39 bits for addresses, up to 40 go out: on the Pi 5 the devices are above
    // 64 GB. The tables themselves are read through the cache as well
    uint64_t control = 25 | 1UL << 8 | 1UL << 10 | 3UL << 12 | 1UL << 23
                       | 2UL << 32;
    asm volatile("dsb sy");
    forget_caches(keep);
    asm volatile("msr mair_el1, %0  \n"
                 "msr tcr_el1, %1   \n"
                 "msr ttbr0_el1, %2 \n"
                 "isb               \n"
                 "tlbi vmalle1      \n"
                 "ic iallu          \n"
                 "dsb sy            \n"
                 "isb               \n"
                 "mrs x3, sctlr_el1 \n"
                 "orr x3, x3, #1    \n"     // MMU
                 "orr x3, x3, #4    \n"     // data cache
                 "msr sctlr_el1, x3 \n"
                 "isb"
                 : : "r"(MAIR), "r"(control), "r"(tables[0])
                 : "x3", "memory");
    core_prepare(MAIR, control, (uint64_t)tables[0]);
}

void mmu_code_loaded(uint64_t start, uint64_t size)
{
    for (uint64_t a = start & ~63UL; a < start + size; a += 64)
        asm volatile("dc cvau, %0" : : "r"(a));
    asm volatile("dsb sy; ic iallu; dsb sy; isb" : : : "memory");
}

// ---- The end of the stack ----

static struct protected {
    uint64_t *entry, old;                   // the entry for 2 MB as it was before
    uint64_t  start, size;
} protected[LEVELS];

// The processor must not see two different translations at the same time. Nobody uses these
// 2 MB in the meantime: the kernel has its own stack
static void replace_entry(uint64_t *entry, uint64_t value)
{
    *(volatile uint64_t *)entry = 0;
    asm volatile("dsb ish; tlbi vmalle1is; dsb ish; isb");
    *(volatile uint64_t *)entry = value;
    asm volatile("dsb ish; isb");
}

int mmu_protect(unsigned owner, uint64_t start, uint64_t size)
{
    const uint64_t block = 512 * PAGE;
    struct protected *p = &protected[owner];

    if (p->entry || start % PAGE || size == 0 || size % PAGE
        || start / block != (start + size - 1) / block)
        return ERR_INVALID;
    uint64_t first = tables[0][start >> 30 & 511];
    if ((first & (VALID | TABLE)) != (VALID | TABLE)) return ERR_INVALID;
    uint64_t *entry = &((uint64_t *)(first & ADDRESS))[start / block % 512];
    if ((*entry & (VALID | TABLE)) != VALID) return ERR_INVALID;
    uint64_t *t = (uint64_t *)memory_allocate(PAGE);
    if (!t) return ERR_MEMORY;

    for (uint64_t i = 0; i < 512; i++) {
        uint64_t address = start / block * block + i * PAGE;
        t[i] = (*entry + i * PAGE) | TABLE;
        if (address >= start && address < start + size) t[i] &= ~FOR_ALL;
    }
    *p = (struct protected){ entry, *entry, start, size };
    replace_entry(entry, (uint64_t)t | VALID | TABLE);
    return 0;
}

void mmu_unprotect(unsigned owner)
{
    struct protected *p = &protected[owner];
    if (p->entry) replace_entry(p->entry, p->old);
    p->entry = 0;
}

int mmu_protected(unsigned owner, uint64_t address)
{
    const struct protected *p = &protected[owner];
    return p->entry && address >= p->start && address < p->start + p->size;
}
