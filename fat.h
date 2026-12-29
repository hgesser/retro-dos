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
