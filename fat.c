// Retro-DOS
// fat.c: FAT32 lesen

#include "bios.h"
#include "fat.h"

void print(const char *s);
void print_hex(uint32_t v);

// gemeinsamer Puffer, gilt nur bis zum nächsten Lesen
static uint8_t sector[512];

// Zahlen lesen, niedrigstes Byte zuerst
static uint32_t get16(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | get16(p + 2) << 16;
}

int fat_mount(struct volume *v, int dev, int partition)
{
    v->cluster_size = 0;
    if (partition < 0 || partition > 3) return -1;

    // MBR: Eintrag der Partition lesen
    if (bios.read_block(dev, 0, sector) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    const uint8_t *entry = &sector[446 + 16 * partition];
    uint8_t type = entry[4];
    if (type != 0x0B && type != 0x0C) return -1;    // FAT32
    uint32_t part = get32(&entry[8]);

    // Bootsektor der Partition
    if (bios.read_block(dev, part, sector) != 0) return -1;
    if (get16(&sector[510]) != 0xAA55) return -1;
    if (get16(&sector[11]) != 512) return -1;       // Bytes pro Block

    v->dev          = dev;
    v->fat_start    = part + get16(&sector[14]);       // + reservierte Blöcke
    v->data_start   = v->fat_start + sector[16] * get32(&sector[36]);
                                        // Anzahl der FATs * Größe einer FAT
    v->root_cluster = get32(&sector[44]);
    v->cluster_size = sector[13];
    return 0;
}

// Die Zählung der Cluster beginnt bei 2
static uint32_t cluster_block(const struct volume *v, uint32_t cluster)
{
    return v->data_start + (cluster - 2) * v->cluster_size;
}

// nächster Cluster der Kette, 0 = Ende (überschreibt sector)
static uint32_t next_cluster(const struct volume *v, uint32_t cluster)
{
    // 128 Einträge zu 4 Bytes pro Block
    if (bios.read_block(v->dev, v->fat_start + cluster / 128, sector) != 0)
        return 0;
    uint32_t next = get32(&sector[cluster % 128 * 4]) & 0x0FFFFFFF;
    if (next < 2 || next >= 0x0FFFFFF7)     // defekt oder Ende
        return 0;
    return next;
}

// Position in einem Verzeichnis
struct dir_pos {
    uint32_t cluster;           // 0 = Ende erreicht
    uint32_t index;             // Eintrag innerhalb des Clusters
};

// nächster Eintrag, 0 = Ende. Er liegt in sector, gilt also
// nur bis zum nächsten Lesen
static const uint8_t *next_entry(const struct volume *v, struct dir_pos *p)
{
    while (p->cluster != 0) {
        if (p->index == v->cluster_size * 16) {     // 16 Einträge pro Block
            p->cluster = next_cluster(v, p->cluster);
            p->index = 0;
            continue;
        }
        uint32_t block = cluster_block(v, p->cluster) + p->index / 16;
        if (bios.read_block(v->dev, block, sector) != 0)
            break;
        const uint8_t *e = &sector[p->index % 16 * 32];
        p->index++;

        if (e[0] == 0x00) break;        // Ende des Verzeichnisses
        if (e[0] == 0xE5) continue;     // gelöscht
        if (e[11] & 0x08) continue;     // Datenträgername oder langer Name
        return e;
    }
    p->cluster = 0;
    return 0;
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

void fat_list(const struct volume *v)
{
    struct dir_pos p = { v->root_cluster, 0 };
    const uint8_t *e;
    while ((e = next_entry(v, &p)))
        if (!(e[11] & 0x02))            // versteckte auslassen
            print_entry(e);
}

// "hello.com" -> "HELLO   COM", 0 = gültiger Name
static int to_83(char *dst, const char *src)
{
    for (int i = 0; i < 11; i++)
        dst[i] = ' ';

    int pos = 0, end = 8;               // erst Name, dann Endung
    for (; *src; src++) {
        char c = *src;
        if (c == '.') {
            if (end == 11 || pos == 0) return -1;
            pos = 8;
            end = 11;
            continue;
        }
        if (pos == end) return -1;      // zu lang
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        dst[pos++] = c;
    }
    return pos == 0 ? -1 : 0;
}

int fat_find(const struct volume *v, const char *name, struct fat_file *f)
{
    char want[11];
    if (to_83(want, name) != 0) return -1;

    struct dir_pos p = { v->root_cluster, 0 };
    const uint8_t *e;
    while ((e = next_entry(v, &p))) {
        if (e[11] & 0x10) continue;     // Verzeichnis
        int i = 0;
        while (i < 11 && e[i] == (uint8_t)want[i]) i++;
        if (i < 11) continue;

        f->cluster = get16(&e[20]) << 16 | get16(&e[26]);
        f->size    = get32(&e[28]);
        return 0;
    }
    return -1;
}

int fat_read(const struct volume *v, const struct fat_file *f, void *dst)
{
    uint8_t *d = dst;
    uint32_t left = f->size;            // noch zu lesende Bytes

    for (uint32_t c = f->cluster; left > 0; c = next_cluster(v, c)) {
        if (c < 2) return -1;           // Kette endet zu früh
        for (uint32_t b = 0; b < v->cluster_size && left > 0; b++) {
            if (bios.read_block(v->dev, cluster_block(v, c) + b, sector) != 0)
                return -1;
            uint32_t n = left < 512 ? left : 512;
            for (uint32_t i = 0; i < n; i++)
                *d++ = sector[i];
            left -= n;
        }
    }
    return 0;
}
