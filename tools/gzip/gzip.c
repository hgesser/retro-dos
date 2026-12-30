// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// gzip.c: pack and unpack gzip files (.gz). Everything else is in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_gzip);
}
