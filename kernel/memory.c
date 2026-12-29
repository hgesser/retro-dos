// Retro-DOS
// memory.c: Speicher für Programme, denen ihre 2 MB nicht reichen
//
// Hinter der RAM-Disk liegen je nach Modell mehrere hundert MB brach. Wir
// führen nur eine Liste der vergebenen Bereiche. Endet ein Programm, bekommen
// wir seine von selbst zurück

#include "bdos.h"
#include "bios.h"
#include "memory.h"

#define MAX_BLOCKS 128
#define PAGE       4096UL

static struct block {
    uint64_t start, end;        // end = 0: Eintrag ist frei
    unsigned owner;             // Nummer des Programms
} blocks[MAX_BLOCKS];

// Ein vergebener Bereich, der diesen berührt, 0 = keiner
static struct block *conflict(uint64_t start, uint64_t end)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && start < b->end && end > b->start) return b;
    return 0;
}

uint64_t memory_allocate(uint64_t bytes)
{
    uint64_t start, limit;
    bios.free_memory(&start, &limit);
    start = (start + PAGE - 1) & ~(PAGE - 1);
    if (bytes == 0 || start >= limit || bytes > limit - start) return 0;
    bytes = (bytes + PAGE - 1) & ~(PAGE - 1);

    struct block *entry = blocks, *b;
    while (entry < blocks + MAX_BLOCKS && entry->end) entry++;
    if (entry == blocks + MAX_BLOCKS) return 0;

    // Die erste Lücke nehmen, die groß genug ist
    while ((b = conflict(start, start + bytes))) start = b->end;
    if (start + bytes > limit) return 0;
    *entry = (struct block){ start, start + bytes, exec_level() };
    return start;
}

int memory_free(uint64_t address)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->end && b->start == address && b->owner == exec_level()) {
            b->end = 0;
            return 0;
        }
    return ERR_INVALID;
}

void memory_free_all(unsigned owner)
{
    for (struct block *b = blocks; b < blocks + MAX_BLOCKS; b++)
        if (b->owner == owner) b->end = 0;
}
