// Retro-DOS
// fat.h

#pragma once
#include <stdint.h>

// eine FAT32-Partition auf einem Gerät
struct volume {
    int      dev;               // Gerätenummer für das BIOS
    uint32_t fat_start;         // erster Block der FAT
    uint32_t data_start;        // Block von Cluster 2
    uint32_t root_cluster;      // Beginn des Hauptverzeichnisses
    uint32_t cluster_size;      // Blöcke pro Cluster, 0 = nicht belegt
};

// Partition 0 bis 3 eines Geräts einbinden, 0 = in Ordnung
int  fat_mount(struct volume *v, int dev, int partition);
void fat_list(const struct volume *v);

#define FAT_NAME_SIZE 256       // 255 Zeichen und Ende-Null

#define ATTR_HIDDEN 0x02
#define ATTR_LABEL  0x08        // Datenträgername
#define ATTR_DIR    0x10
#define ATTR_LFN    0x0F        // Teil eines langen Namens

// ein Verzeichniseintrag, Namen in CP437
struct fat_entry {
    char     name[FAT_NAME_SIZE];   // langer Name, sonst der kurze
    char     short_name[13];        // immer 8.3, z. B. "EINLA~1.TXT"
    uint8_t  attr;
    uint32_t cluster;               // erster Cluster
    uint32_t size;                  // Größe in Bytes
};

// Datei im Hauptverzeichnis suchen, 0 = gefunden.
// Passt der lange oder der kurze Name, zählt es als Treffer
int fat_find(const struct volume *v, const char *name, struct fat_entry *f);
// ganze Datei nach dst lesen, 0 = in Ordnung
int fat_read(const struct volume *v, const struct fat_entry *f, void *dst);
