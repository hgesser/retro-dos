// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// hello.c

#include <libintl.h>
#include <stdint.h>
#include "bdos.h"

static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

uint64_t dos_main(const char *args)
{
    out(_("Hello from HELLO.COM, address "));
    uint64_t a = (uint64_t)&dos_main;
    for (int shift = 28; shift >= 0; shift -= 4)
        bdos_call(0x02, "0123456789ABCDEF"[(a >> shift) & 0xF]);
    out("\r\n");
    out(_("Parameters: "));
    out(args);
    out("\r\n");
    return 3;
}
