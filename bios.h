// Retro-DOS
// bios.h

#pragma once

struct bios {
    void (*conout)(char c);
    char (*conin)(void);
};

extern const struct bios bios;


