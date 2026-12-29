// Retro-DOS
// mmu.c: Speicherverwaltung und Daten-Cache
//
// Retro-DOS braucht die MMU nicht zum Umrechnen von Adressen. Ohne sie hält
// der Prozessor aber den ganzen Speicher für Geräteregister, und bei denen
// ist der Cache verboten. In den Tabellen steht darum zu jedem Bereich nur,
// was dort liegt.
//
// Eine Tabelle hat 512 Einträge. In der ersten (Stufe 1) steht jeder für
// 1 GB, in Stufe 2 für 2 MB und in Stufe 3 für 4 KB. Ein Eintrag beschreibt
// entweder den ganzen Block oder verweist auf eine Tabelle der nächsten Stufe

#include "bios.h"
#include "mmu.h"

#define PAGE       4096UL
#define TABLES     10

#define VALID      (1UL << 0)
#define TABLE      (1UL << 1)       // Verweis, in Stufe 3: Seite
#define ATTR(n)    ((uint64_t)(n) << 2)     // Nummer in MAIR
#define FOR_ALL    (1UL << 6)       // auch Programme (EL0) dürfen zugreifen
#define READ_ONLY  (1UL << 7)
#define SHARED     (3UL << 8)
#define USED       (1UL << 10)      // sonst meldet er den ersten Zugriff
#define NO_EXEC    (3UL << 53)      // weder Kernel noch Programme
#define NO_EXEC_KERNEL (1UL << 53)

#define ADDRESS    0x0000FFFFFFFFF000UL

// Arten von Speicher: 0 = Register, 1 = ohne Cache, 2 = mit Cache
#define MAIR 0xFF4400UL

static const uint64_t kinds[] = {
    [MMU_MEMORY] = ATTR(2) | SHARED | FOR_ALL | NO_EXEC_KERNEL,
    [MMU_CODE]   = ATTR(2) | SHARED | FOR_ALL | READ_ONLY,
    [MMU_SCREEN] = ATTR(1) | SHARED | NO_EXEC,
    [MMU_DEVICE] = ATTR(0) | NO_EXEC,
};

static uint64_t tables[TABLES][512] __attribute__((aligned(4096)));
static int      tables_used = 1;            // die erste ist Stufe 1

extern char __code_start[], __code_end[];   // aus linker.ld
extern char __devices_start[], __devices_end[];

// Tabelle unter diesem Eintrag. Beschreibt er bisher einen ganzen Block,
// dann sagt die neue Tabelle zunächst dasselbe. size = Größe ihrer Blöcke
static uint64_t *table_below(uint64_t *entry, uint64_t size)
{
    if ((*entry & (VALID | TABLE)) == (VALID | TABLE))
        return (uint64_t *)(*entry & ADDRESS);
    if (tables_used == TABLES) {
        print("MMU: zu wenig Tabellen\r\n");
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
        // Den größten Block suchen, der hier passt
        while (size > PAGE && (start % size != 0 || end - start < size)) {
            t = table_below(&t[start / size % 512], size / 512);
            size /= 512;
        }
        // Lag hier schon eine feinere Tabelle, wird sie nicht mehr gebraucht
        t[start / size % 512] = start | kinds[kind] | USED | VALID
                                | (size == PAGE ? TABLE : 0);
        start += size;
    }
}

// Alles in den Daten-Caches für ungültig erklären, ohne es zu schreiben.
// Bis hierher lief alles an ihnen vorbei, sie enthalten höchstens Altes.
// Wie groß sie sind, sagt der Prozessor
static void forget_caches(void)
{
    uint64_t levels;
    asm volatile("mrs %0, clidr_el1" : "=r"(levels));
    for (uint64_t level = 0; level < (levels >> 24 & 7); level++) {
        if ((levels >> level * 3 & 7) < 2) continue;    // nur für Befehle
        uint64_t shape;
        asm volatile("msr csselr_el1, %1; isb; mrs %0, ccsidr_el1"
                     : "=r"(shape) : "r"(level << 1));
        uint32_t line_bits = (shape & 7) + 4;
        uint32_t last_way  = shape >> 3 & 0x3FF;
        uint32_t last_set  = shape >> 13 & 0x7FFF;
        uint32_t way_shift = last_way ? __builtin_clz(last_way) : 0;
        for (uint64_t way = 0; way <= last_way; way++)
            for (uint64_t set = 0; set <= last_set; set++)
                asm volatile("dc isw, %0" : : "r"(way << way_shift
                                    | set << line_bits | level << 1));
    }
    asm volatile("dsb sy; isb");
}

void mmu_start(void)
{
    mmu_map((uint64_t)__code_start, (uint64_t)__code_end, MMU_CODE);
    mmu_map((uint64_t)__devices_start, (uint64_t)__devices_end, MMU_DEVICE);

    // 39 Bit für Adressen, hinaus gehen bis zu 36. Auch die Tabellen selbst
    // liest er über den Cache
    uint64_t control = 25 | 1UL << 8 | 1UL << 10 | 3UL << 12 | 1UL << 23
                       | 1UL << 32;
    asm volatile("dsb sy");
    forget_caches();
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
                 "orr x3, x3, #4    \n"     // Daten-Cache
                 "msr sctlr_el1, x3 \n"
                 "isb"
                 : : "r"(MAIR), "r"(control), "r"(tables[0])
                 : "x3", "memory");
}

void mmu_code_loaded(uint64_t start, uint64_t size)
{
    for (uint64_t a = start & ~63UL; a < start + size; a += 64)
        asm volatile("dc cvau, %0" : : "r"(a));
    asm volatile("dsb sy; ic iallu; dsb sy; isb" : : : "memory");
}
