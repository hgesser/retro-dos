// Retro-DOS
// fat.c: FAT32 lesen

#include "bios.h"
#include "fat.h"

void print(const char *s);
void print_hex(uint32_t v);

static uint8_t sector[512];

static uint32_t fat_start;      // erster Block der FAT
static uint32_t data_start;     // Block von Cluster 2
static uint32_t root_cluster;   // Beginn des Hauptverzeichnisses
static uint32_t cluster_size;   // Blöcke pro Cluster

// Zahlen lesen, niedrigstes Byte zuerst
static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

int fat_mount(void)
{
    // MBR: erste Partition suchen
    if (bios.read_block(0, sector) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    uint8_t type = sector[446 + 4];
    if (type != 0x0B && type != 0x0C) return -1;    // FAT32
    uint32_t part = get32(&sector[446 + 8]);

    // Bootsektor der Partition
    if (bios.read_block(part, sector) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    if (get16(&sector[11]) != 512) return -1;       // Bytes pro Block

    cluster_size = sector[13];
    fat_start    = part + get16(&sector[14]);       // + reservierte Blöcke
    data_start   = fat_start + sector[16] * get32(&sector[36]);
                                        // Anzahl der FATs * Größe einer FAT
    root_cluster = get32(&sector[44]);
    return 0;
}

// Die Zählung der Cluster beginnt bei 2
static uint32_t cluster_block(uint32_t cluster)
{
    return data_start + (cluster - 2) * cluster_size;
}

// nächster Cluster der Kette, 0 = Ende (überschreibt sector)
static uint32_t next_cluster(uint32_t cluster)
{
    // 128 Einträge zu 4 Bytes pro Block
    if (bios.read_block(fat_start + cluster / 128, sector) != 0)
        return 0;
    uint32_t next = get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
    if (next < 2 || next >= 0x0FFFFFF7)     // defekt oder Ende
        return 0;
    return next;
}

static void print_entry(const uint8_t *e)
{
    char name[12];
    for (int i = 0; i < 11; i++)            // 8 Zeichen Name, 3 Endung
        name[i] = e[i];
    name[11] = 0;
    print(name);
    print("  ");
    if (e[11] & 0x10) print("<DIR>");
    else              print_hex(get32(&e[28]));     // Größe
    print("\r\n");
}

void fat_list(void)
{
    for (uint32_t c = root_cluster; c != 0; c = next_cluster(c)) {
        for (uint32_t b = 0; b < cluster_size; b++) {
            if (bios.read_block(cluster_block(c) + b, sector) != 0)
                return;
            for (int i = 0; i < 512; i += 32) {
                const uint8_t *e = &sector[i];
                if (e[0] == 0x00) return;       // Ende des Verzeichnisses
                if (e[0] == 0xE5) continue;     // gelöscht
                if (e[11] & 0x0A) continue;     // versteckt, Datenträgername
                                                // oder langer Dateiname
                print_entry(e);
            }
        }
    }
}
