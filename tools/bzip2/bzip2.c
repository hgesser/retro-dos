// Retro-DOS
// bzip2.c: bzip2-Dateien (.bz2) packen und entpacken. Alles Weitere steht in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_bzip2);
}
