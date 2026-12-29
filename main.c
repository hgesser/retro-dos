// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "clock.h"
#include "drives.h"

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        bios.conout(*s);
        s++;
    }
    
}


void print_digits(uint32_t v, int digits)
{
    while (digits-- > 0)
        bios.conout("0123456789abcdef"[v >> (4 * digits) & 0xF]);
}

void print_decimal(uint32_t v)
{
    if (v >= 10) print_decimal(v / 10);
    bios.conout('0' + v % 10);
}


// Ein Zugriff auf eine Adresse, an der nichts ist, löst eine Ausnahme aus.
// Während einer Probe merkt sich exception() das nur und macht nach dem
// Ladebefehl weiter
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

    // synchron aus EL1 (4) oder EL0 (8), Ursache SVC
    if ((nr == 4 || nr == 8) && (esr >> 26) == 0x15) {
        bdos(f);
        return;
    }

    // synchron aus EL1, Ursache Datenzugriff
    if (probing && nr == 4 && (esr >> 26) == 0x25) {
        probe_failed = 1;
        f->elr += 4;
        return;
    }

    print("\r\n*** Ausnahme ");  print_hex(nr);
    print("\r\nESR: ");          print_hex(esr);
    print("\r\nELR: ");          print_hex(f->elr);
    print("\r\nFAR: ");          print_hex(far);
    print("\r\n");
    if (nr >= 8)                    // Fehler im Programm, nicht im Kernel
        exit_user((uint64_t)-1);
    for (;;)
        asm volatile("wfe");
}




void main (void) {
    // Initialisierung
    bios.init();
    
    // Begruessung
    /*
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);
    */
    
    clock_init();
    ramdisk_init();                 // dort liegen die Namen der Geräte
    bios.find_devices();
    drives_init();

    const char *args = "/p";        // nur beim ersten Mal autoexec.bat
    for (;;) {
        exec("a:\\dos\\command.com", args, 0);
        args = "";
        print("\r\nProgramm beendet, Code "); print_hex(exec_code()); print("\r\n");
    }
}
