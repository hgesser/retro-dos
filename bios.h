// Retro-DOS
// bios.h

#pragma once

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
    void (*init)(void);
};

extern const struct bios bios;


