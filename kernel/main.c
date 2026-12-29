// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "clock.h"
#include "drives.h"

// Meldungen, die warten müssen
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
    drives_update();

    const char *args = "/p";        // nur beim ersten Mal autoexec.bat
    for (;;) {
        exec("a:\\dos\\command.com", args, 0);
        args = "";
        print("\r\nProgramm beendet, Code "); print_hex(exec_code()); print("\r\n");
    }
}
