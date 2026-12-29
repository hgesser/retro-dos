// Retro-DOS
// program.h: Kopf einer Programmdatei. tools/crt0.S legt ihn an, der Kernel
// prüft ihn vor dem Start

#pragma once
#include <stdint.h>

#define PROGRAM_MAGIC   "RETRODOS"
#define PROGRAM_VERSION 1       // erhöhen, wenn alte Programme nicht mehr
                                // laufen, auch in crt0.S

struct program_header {
    uint32_t jump;              // Sprung über den Kopf, hier geht es los
    char     magic[8];
    uint32_t version;
    uint32_t file_size;         // so lang ist die Datei mindestens
    uint32_t memory_size;       // dazu die nicht vorbelegten Variablen
    uint32_t reserved[2];       // 0
};
