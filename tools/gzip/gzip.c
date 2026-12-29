// Retro-DOS
// gzip.c: gzip-Dateien (.gz) packen und entpacken. Alles Weitere steht in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_gzip);
}
