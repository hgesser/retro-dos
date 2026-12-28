// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"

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


void exception(uint64_t nr, uint64_t esr, uint64_t elr, uint64_t far)
{
    print("\r\n*** Ausnahme ");  print_hex(nr);
    print("\r\nESR: ");          print_hex(esr);
    print("\r\nELR: ");          print_hex(elr);
    print("\r\nFAR: ");          print_hex(far);
    print("\r\n");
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
    
    // Test SVC
    //asm volatile("svc #0");
    //uint32_t w;
    //asm volatile("ldr %w0, [%1]" : "=r"(w) : "r"(0x80001UL));
    
    // Eingabe / Ausgabe-Schleife
    char c;
    for (;;) {
        c = bios.conin();
        bios.conout(c);
        if (c=='\r') bios.conout('\n');
    }
}


