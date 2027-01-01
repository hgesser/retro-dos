// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "clock.h"
#include "core.h"
#include "log.h"
#include "drives.h"
#include "net.h"
#include "wlan.h"

// Accessing an address where there is nothing raises an exception. During a
// probe exception() only notes that and continues after the load instruction
static volatile int probing = 0, probe_failed;

int64_t firmware_call(uint64_t function, uint64_t x, uint64_t y, uint64_t z)
{
    register uint64_t x0 asm("x0") = function;
    register uint64_t x1 asm("x1") = x;
    register uint64_t x2 asm("x2") = y;
    register uint64_t x3 asm("x3") = z;
    probe_failed = 0;
    probing = 1;
    asm volatile("smc #0" : "+r"(x0), "+r"(x1), "+r"(x2), "+r"(x3) : :
                 "x4", "x5", "x6", "x7", "x8", "x9", "x10", "x11", "x12", "x13",
                 "x14", "x15", "x16", "x17", "memory");
    probing = 0;
    return probe_failed ? ERR_NOT_FOUND : (int64_t)x0;
}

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
        kernel_lock();
        bdos(f);
        kernel_unlock();
        return;
    }

    // synchronous from EL1, cause data access, or an instruction that does not exist
    if (probing && nr == 4 && ((esr >> 26) == 0x25 || (esr >> 26) == 0)) {
        probe_failed = 1;
        f->elr += 4;
        return;
    }

    if (nr >= 8) kernel_lock();     // in the kernel this core already has it
    if (core_number() != 0 && nr >= 8) {
        // The screen belongs to another program
        log_start(LOG_WARN, "core");
        print("exception ");         print_hex(nr);
        print(", ESR ");             print_hex(esr);
        print(", ELR ");             print_hex(f->elr);
        print(", FAR ");             print_hex(far);
        log_end();
        exit_user((uint64_t)-1);
    }

    print_now();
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
    wlan_start();
    kernel_lock();                  // programs run without it
    cores_start();

    // COMMAND.COM stays forever, so it only gets here again after a crash. Then without
    // autoexec.bat, which may be the reason
    const char *args = "/p";
    for (;;) {
        exec("a:\\dos\\command.com", args, 0);
        args = "/p /d";
        print("\r\nProgram ended, code "); print_hex(exec_code()); print("\r\n");
    }
}
