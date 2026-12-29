// Retro-DOS
// bios.h

#pragma once
#include <stdint.h>

// Gerätenummern für read_block
#define DEV_RAMDISK 0
#define DEV_SD      1

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
    int  (*conready)(void);     // 1 = conin hat ein Zeichen und wartet nicht
    void (*init)(void);
    int  (*read_block)(int dev, uint32_t block, void *buf);  // 0 = in Ordnung
    int  (*write_block)(int dev, uint32_t block, const void *buf);
};

extern const struct bios bios;


