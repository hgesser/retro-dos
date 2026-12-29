// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"

void print_hex(uint32_t v);

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        bios.conout(*s);
        s++;
    }
    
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




static uint8_t sector[512];

// 32-Bit-Zahl lesen, niedrigstes Byte zuerst
static uint32_t get32(const uint8_t *p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}

// Test: Partitionstabelle in Block 0 anzeigen
static void disk_test(void)
{
    bios.read_block(0, sector);
    print("Kennung:   "); print_hex(sector[510] << 8 | sector[511]); print("\r\n");
    print("Typ:       "); print_hex(sector[446 + 4]);         print("\r\n");
    print("Startblock:"); print_hex(get32(&sector[446 + 8]));  print("\r\n");
    print("Bloecke:   "); print_hex(get32(&sector[446 + 12])); print("\r\n");
}

void main (void) {
    // Initialisierung
    bios.init();
    
    // Test, ob wir in EL 1 (kernel) sind
    uint64_t el;
    asm volatile("mrs %0, CurrentEL" : "=r"(el));
    print("EL: "); print_hex((el >> 2) & 3); print("\r\n");

    // Begruessung
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);
    
    disk_test();

    for (;;) {
        exec("command.com", "");
        print("\r\nProgramm beendet, Code "); print_hex(exec_code()); print("\r\n");
    }
}
