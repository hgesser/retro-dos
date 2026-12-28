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




void main (void) {
    // Initialisierung
    bios.init();

    // Begruessung
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);

    // Test mit Scrollen
    for (int i=0; i<1024; i++) {
        print_hex(i); bios.conout(' '); print (greetings);
    }
    
    // Eingabe / Ausgabe-Schleife
    char c;
    for (;;) {
        c = bios.conin();
        bios.conout(c);
        if (c=='\r') bios.conout('\n');
    }
}


