// Retro-DOS
// partition.h: Partitionen eines Datenträgers finden

#pragma once
#include <stdint.h>

struct partition {
    uint32_t start;             // erster Block
    int      number;            // ab 1 wie unter Linux, 0 = ganzes Medium
    int      type;              // Typ laut MBR, -1 = GPT
    int      efi;               // gehört der Firmware eines PCs
};

// Partitionen suchen, höchstens max. Liefert ihre Zahl oder PART_...
#define PART_UNREADABLE -1      // Gerät fehlt oder lässt sich nicht lesen
#define PART_NONE       -2      // keine Partitionstabelle
int partitions_find(int dev, struct partition *list, int max);

// Dateisystem einer Partition benennen, die wir nicht einbinden können
const char *partition_system(int dev, const struct partition *p);
