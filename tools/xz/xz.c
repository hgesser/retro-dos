// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// xz.c: pack and unpack xz files (.xz). Everything else is in libs/pack

#include "pack.h"

int main(int argc, char **argv)
{
    return pack_main(argc, argv, &pack_xz);
}
