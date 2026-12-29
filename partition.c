// Retro-DOS
// partition.c: Partitionen eines Datenträgers finden
//
// Der klassische MBR in Block 0 hat vier Einträge. Einer davon darf eine
// erweiterte Partition sein, sie enthält eine Kette weiterer Tabellen.
// Neuere Datenträger benutzen GPT und haben im MBR nur einen Platzhalter

#include "bios.h"
#include "fat.h"
#include "partition.h"

static uint8_t block[512];

static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

static int same(const uint8_t *p, const char *s)
{
    while (*s)
        if (*p++ != (uint8_t)*s++) return 0;
    return 1;
}

// Block lesen, 0 = in Ordnung
static int load(int dev, uint32_t n)
{
    return bios.read_block(dev, n, block);
}

#define TYPE_GPT 0xEE
#define TYPE_EFI 0xEF

static int is_extended(uint8_t type)
{
    return type == 0x05 || type == 0x0F || type == 0x85;
}

// Kette der erweiterten Partition: jede Tabelle nennt eine Partition und
// die nächste Tabelle
static int find_logical(int dev, uint32_t first, struct partition *list,
                        int count, int max)
{
    uint32_t table = first;
    for (int number = 5; number < 64 && count < max; number++) {
        if (load(dev, table) != 0 || get16(&block[510]) != 0xAA55) break;
        const uint8_t *e = &block[446];
        if (e[4] != 0 && get32(&e[8]) != 0)
            list[count++] = (struct partition){ table + get32(&e[8]), number,
                                                e[4], 0 };
        e += 16;
        if (!is_extended(e[4]) || get32(&e[8]) == 0) break;
        table = first + get32(&e[8]);
    }
    return count;
}

static int find_gpt(int dev, struct partition *list, int max)
{
    int count = 0;
    if (load(dev, 1) != 0 || !same(block, "EFI PART")) return PART_NONE;
    uint32_t table = get32(&block[72]), entries = get32(&block[80]);
    uint32_t size  = get32(&block[84]);
    if (get32(&block[76]) != 0 || (size != 128 && size != 256 && size != 512))
        return PART_NONE;
    if (entries > 128) entries = 128;

    for (uint32_t i = 0; i < entries && count < max; i++) {
        if (i % (512 / size) == 0 && load(dev, table + i / (512 / size)) != 0)
            break;
        const uint8_t *e = &block[i % (512 / size) * size];
        // Die ersten 16 Bytes sind die Art, lauter Nullen = unbenutzt. Wir
        // rechnen mit 32 Bits, also bis 2 TB
        if (get32(e) == 0 && get32(e + 4) == 0) continue;
        if (get32(e + 36) != 0) continue;
        int efi = get32(e) == 0xC12A7328 && get32(e + 4) == 0x11D2F81F;
        list[count++] = (struct partition){ get32(e + 32), i + 1, -1, efi };
    }
    return count;
}

int partitions_find(int dev, struct partition *list, int max)
{
    if (load(dev, 0) != 0) return PART_UNREADABLE;
    if (fat_is_boot(block)) {       // nicht partitioniert, wie eine Diskette
        list[0] = (struct partition){ 0, 0, 0, 0 };
        return 1;
    }
    if (get16(&block[510]) != 0xAA55) return PART_NONE;

    uint8_t table[64];
    for (int i = 0; i < 64; i++) table[i] = block[446 + i];
    for (int i = 0; i < 4; i++)
        if (table[i * 16 + 4] == TYPE_GPT) return find_gpt(dev, list, max);

    // Exfat und andere ohne Partitionen haben an dieser Stelle Programmcode.
    // In einer echten Tabelle ist das erste Byte 0 oder 80
    for (int i = 0; i < 4; i++)
        if (table[i * 16] & 0x7F) return PART_NONE;

    int count = 0;
    for (int i = 0; i < 4 && count < max; i++) {
        const uint8_t *e = &table[i * 16];
        uint8_t type = e[4];
        if (type == 0 || get32(&e[8]) == 0 || is_extended(type)) continue;
        list[count++] = (struct partition){ get32(&e[8]), i + 1, type,
                                            type == TYPE_EFI };
    }
    for (int i = 0; i < 4; i++)
        if (is_extended(table[i * 16 + 4]))
            count = find_logical(dev, get32(&table[i * 16 + 8]), list, count,
                                 max);
    return count > 0 ? count : PART_NONE;
}

const char *partition_system(int dev, const struct partition *p)
{
    if (load(dev, p->start) != 0)      return "nicht lesbar";
    if (same(&block[3], "EXFAT"))      return "exFAT";
    if (same(&block[3], "NTFS"))       return "NTFS";
    if (same(&block[54], "FAT12"))     return "FAT12";
    if (same(&block[54], "FAT16"))     return "FAT16";
    if (same(&block[32], "NXSB"))      return "APFS";
    if (load(dev, p->start + 2) == 0) {
        if (get16(&block[56]) == 0xEF53)                    return "Linux";
        if (same(block, "H+") || same(block, "HX"))         return "HFS+";
    }
    if (p->type == 0x0B || p->type == 0x0C) return "FAT32, aber beschädigt";
    return "unbekannt";
}
