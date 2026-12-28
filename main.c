// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"

void pi4_mbox_test(void);
void pi4_fb_init(void);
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


// erstes "Programm": kennt nur das BDOS, nicht das BIOS
static uint64_t program(void)
{
    bdos_call(0x09, (uint64_t)"Hallo aus dem Programm.\r\n");
    for (;;) {
        char c = bdos_call(0x01, 0);
        if (c == '\r') bdos_call(0x02, '\n');
        if (c == 0x1B) return 0;
    }
}


// Stack für das Programm
static uint8_t user_stack[16384] __attribute__((aligned(16)));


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
    
    // Der Stack wächst abwärts, also das Ende übergeben
    for (;;) {
        uint64_t code = run_user(program, user_stack + sizeof user_stack);
        print("\r\nProgramm beendet, Code "); print_hex(code); print("\r\n");
    }
}


