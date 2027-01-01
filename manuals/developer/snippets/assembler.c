// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// assembler.c: calls the BDOS without the C library

#include <stdint.h>

static void print(const char *text)
{
    register uint64_t x8 asm("x8") = 0x09;      // number of the function
    register uint64_t x0 asm("x0") = (uint64_t)text;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
}

int main(void)
{
    print("Hello from the BDOS\r\n");
    return 0;
}
