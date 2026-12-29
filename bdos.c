// Retro-DOS
// bdos.c

#include "bios.h"
#include "bdos.h"
#include "fat.h"

#define MAX_DRIVES 26

static struct volume drives[MAX_DRIVES];    // 0 = A:, 1 = B:, ...

void bdos_init(void)
{
    fat_mount(&drives[0], DEV_RAMDISK, 0);  // A: ist die RAM-Disk
}

struct volume *get_drive(int drive)
{
    if (drive < 0 || drive >= MAX_DRIVES || drives[drive].cluster_size == 0)
        return 0;
    return &drives[drive];
}

static void print_str(const char *s)
{
    while (*s)
        bios.conout(*s++);
}

// Zeile mit Backspace einlesen, Enter beendet
static void read_line(uint8_t *buf)
{
    uint8_t max = buf[0];
    uint8_t n = 0;

    if (max == 0) return;

    for (;;) {
        char c = bios.conin();
        if (c == '\r')
            break;
        if (c == '\b' || c == 0x7F) {
            if (n > 0) {
                n--;
                print_str("\b \b");     // zurück, löschen, zurück
            }
            continue;
        }
        if ((uint8_t)c < 0x20 || n >= max - 1)
            continue;                   // Steuerzeichen oder voll
        buf[2 + n++] = c;
        bios.conout(c);
    }
    buf[1] = n;
    buf[2 + n] = 0;
    print_str("\r\n");
}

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
            print_str((const char *)f->x[0]);
            break;
        case 0x0A:          // Zeile lesen, x0 = Puffer
            read_line((uint8_t *)f->x[0]);
            break;
        case 0x4B:          // Programm starten: x0 = Name, x1 = Parameter
            f->x[0] = exec((const char *)f->x[0], (const char *)f->x[1]);
            break;
        case 0x4D:          // Rückgabewert des letzten Programms
            f->x[0] = exec_code();
            break;
        case 0x4C:          // Programm beenden, Code in x0
            exit_user(f->x[0]);
        default:            // unbekannte Funktion
            f->x[0] = (uint64_t)-1;
    }
}
