// Retro-DOS
// hello.c

#include <stdint.h>
#include "bdos.h"

static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

uint64_t dos_main(const char *args)
{
    out("Hallo aus HELLO.COM, Adresse ");
    uint64_t a = (uint64_t)&dos_main;
    for (int shift = 28; shift >= 0; shift -= 4)
        bdos_call(0x02, "0123456789ABCDEF"[(a >> shift) & 0xF]);
    out("\r\nParameter: ");
    out(args);
    out("\r\n");
    return 3;
}
