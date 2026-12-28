// Retro-DOS
// bdos.c

#include "bios.h"
#include "bdos.h"

void bdos(struct frame *f)
{
    switch (f->x[8]) {
        case 0x01: {        // Zeichen lesen, mit Echo
            char c = bios.conin();
            bios.conout(c);
            f->x[0] = (uint8_t)c;
            break;
        }
        case 0x02:          // Zeichen ausgeben
            bios.conout((char)f->x[0]);
            break;
        case 0x09:          // Text ausgeben, endet mit 0
            for (const char *s = (const char *)f->x[0]; *s; s++)
                bios.conout(*s);
            break;
        case 0x4C:          // Programm beenden, Code in x0
            exit_user(f->x[0]);
        default:            // unbekannte Funktion
            f->x[0] = (uint64_t)-1;
    }
}
