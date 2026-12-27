// Retro-DOS
// main.c

#include "bios.h"

void pi4_mbox_test(void);

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        bios.conout(*s);
        s++;
    }
    
}




void main (void) {

    // Begruessung
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);
    
    pi4_mbox_test();

    // Eingabe / Ausgabe-Schleife
    char c;
    for (;;) {
        c = bios.conin();
        bios.conout(c);
        if (c=='\r') bios.conout('\n');
    }
}


