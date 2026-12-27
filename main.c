// Retro-DOS
// main.c

#include "bios.h"

void pi4_mbox_test(void);
void pi4_fb_init(void);

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        bios.conout(*s);
        s++;
    }
    
}




void main (void) {

    
    // pi4_mbox_test();
    
    pi4_fb_init();

    // Begruessung
    const char *greetings = "Welcome to RetroDOS.\r\n";
    print (greetings);

    // Eingabe / Ausgabe-Schleife
    char c;
    for (;;) {
        c = bios.conin();
        bios.conout(c);
        if (c=='\r') bios.conout('\n');
    }
}


