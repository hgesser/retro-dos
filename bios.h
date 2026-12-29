// Retro-DOS
// bios.h

#pragma once
#include <stdint.h>

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
    void (*init)(void);
    int  (*read_block)(uint32_t block, void *buf);   // 0 = in Ordnung
};

extern const struct bios bios;


