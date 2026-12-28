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




// Speicherbereich für Programme: Code ab PROG_BASE,
// Stack ab PROG_END abwärts
#define PROG_BASE 0x200000UL    // muss zu program.ld passen
#define PROG_END  0x400000UL

static const uint8_t command_com[] = {
#embed "command.com"
};

static void load_program(const uint8_t *image, uint64_t size)
{
    uint8_t *dst = (uint8_t *)PROG_BASE;
    for (uint64_t i = 0; i < size; i++)
        dst[i] = image[i];

    // veraltete Befehle aus den Caches werfen
    asm volatile("dsb sy");
    for (uint64_t a = PROG_BASE; a < PROG_BASE + size; a += 64)
        asm volatile("dc ivac, %0" : : "r"(a));
    asm volatile("dsb sy \n ic iallu \n dsb sy \n isb");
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
    
    // Der Stack wächst abwärts, also das Ende übergeben
    for (;;) {
        load_program(command_com, sizeof command_com);
        uint64_t code = run_user((uint64_t (*)(void))PROG_BASE,
                                 (void *)PROG_END);
        print("\r\nProgramm beendet, Code "); print_hex(code); print("\r\n");
    }
}


