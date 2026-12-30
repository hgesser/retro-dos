// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bzip2.c: pack and unpack bzip2 files (.bz2). Everything else is in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_bzip2);
}
