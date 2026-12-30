// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "clock.h"
#include "drives.h"
#include "net.h"

// Messages that have to wait
static char collected[2048];
static int  collected_length = 0, collecting = 0;

static void put (char c)
{
    if (!collecting)
        bios.conout(c);
    else if (collected_length < (int)sizeof collected)
        collected[collected_length++] = c;
}

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        put(*s);
        s++;
    }
    
}

void print_later(int on)
{
    collecting = on;
}

int print_waiting(void)
{
    return collected_length > 0;
}

void print_collected(void)
{
    for (int i = 0; i < collected_length; i++) bios.conout(collected[i]);
    collected_length = 0;
}

void print_hex(uint32_t v)
{
    for (int shift = 28; shift >= 0; shift -= 4)
        put("0123456789ABCDEF"[(v >> shift) & 0xF]);
}

void print_digits(uint32_t v, int digits)
{
    while (digits-- > 0)
        put("0123456789abcdef"[v >> (4 * digits) & 0xF]);
}

void print_decimal(uint32_t v)
{
    if (v >= 10) print_decimal(v / 10);
    put('0' + v % 10);
}


// Accessing an address where there is nothing raises an exception. During a
// probe exception() only notes that and continues after the load instruction
static volatile int probing = 0, probe_failed;

int probe_read(uintptr_t address, uint32_t *value)
{
    uint32_t v;
    probe_failed = 0;
    probing = 1;
    asm volatile("ldr %w0, [%1]; dsb sy; isb" : "=&r"(v) : "r"(address)
                 : "memory");
    probing = 0;
    if (probe_failed) return 0;
    *value = v;
    return 1;
}

void exception(uint64_t nr, struct frame *f)
{
    uint64_t esr, far;
    asm volatile("mrs %0, esr_el1" : "=r"(esr));
    asm volatile("mrs %0, far_el1" : "=r"(far));

    // synchronous from EL1 (4) or EL0 (8), cause SVC
    if ((nr == 4 || nr == 8) && (esr >> 26) == 0x15) {
        bdos(f);
        return;
    }

    // synchronous from EL1, cause data access
    if (probing && nr == 4 && (esr >> 26) == 0x25) {
        probe_failed = 1;
        f->elr += 4;
        return;
    }

    print("\r\n*** Exception ");  print_hex(nr);
    print("\r\nESR: ");          print_hex(esr);
    print("\r\nELR: ");          print_hex(f->elr);
    print("\r\nFAR: ");          print_hex(far);
    print("\r\n");
    if (nr >= 8)                    // error in the program, not in the kernel
        exit_user((uint64_t)-1);
    for (;;)
        asm volatile("wfe");
}




void main (void) {
    // Initialization
    bios_select();
    bios.init();
    
    // Greeting
    /*
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);
    */
    
    clock_init();
    ramdisk_init();                 // the names of the devices are there
    bios.find_devices();
    net_init();
    drives_update();

    const char *args = "/p";        // autoexec.bat only the first time
    for (;;) {
        exec("a:\\dos\\command.com", args, 0);
        args = "";
        print("\r\nProgram ended, code "); print_hex(exec_code()); print("\r\n");
    }
}
