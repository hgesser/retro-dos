// Retro-DOS
// xz.c: xz-Dateien (.xz) packen und entpacken. Alles Weitere steht in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_xz);
}
