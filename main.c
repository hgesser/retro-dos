// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"
#include "path.h"
#include "clock.h"

void print (const char *s) {
    for (;;) {
        if (*s==0) break;
        bios.conout(*s);
        s++;
    }
    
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




// Das Gerät ist lesbar, wurde aber kein Laufwerk: warum?
static void explain(int dev, const char *name)
{
    uint8_t block[512];
    if (bios.read_block(dev, 0, block) != 0) return;    // nichts da

    if (block[510] != 0x55 || block[511] != 0xAA) {
        print(name);  print(": nicht partitioniert.\r\n");
        return;
    }
    if (block[0] == 0xEB || block[0] == 0xE9) {     // gleich ein Bootsektor
        print(name);  print(": ohne Partitionen, Dateisystem \"");
        const uint8_t *system = &block[block[3] == 'E' ? 3 : 54];
        for (int i = 0; i < 8; i++)                 // "EXFAT", "FAT16"
            bios.conout(system[i] >= ' ' && system[i] < 0x7F ? system[i] : '.');
        print("\".\r\nRetro-DOS braucht FAT32.\r\n");
        return;
    }
    uint8_t type = block[446 + 4];      // erste Partition
    print(name);  print(": Partition 1 ist nicht lesbar, Typ ");
    print_hex(type);
    switch (type) {
        case 0x00: print(" (leer)");            break;
        case 0x01:
        case 0x04:
        case 0x06:
        case 0x0E: print(" (FAT12/FAT16)");     break;
        case 0x07: print(" (exFAT oder NTFS)"); break;
        case 0x0B:
        case 0x0C: print(" (FAT32, aber beschädigt)"); break;
        case 0x83: print(" (Linux)");           break;
        case 0xEE: print(" (GPT)");             break;
    }
    print(".\r\nRetro-DOS braucht FAT32 mit MBR.\r\n");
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
    
    clock_init();
    drives_init();
    if (!get_drive(0))
        print("Laufwerk A: nicht gefunden.\r\n");
    if (!get_drive(2)) explain(DEV_SD, "SD-Karte");
    for (int i = 0; i < USB_DISKS; i++) {
        if (get_drive(3 + i)) {
            print("USB-Stick: Laufwerk ");  bios.conout('D' + i);
            print(":\r\n");
        } else {
            explain(DEV_USB + i, "USB-Stick");
        }
    }

    const char *args = "/p";        // nur beim ersten Mal autoexec.bat
    for (;;) {
        exec("a:\\dos\\command.com", args, 0);
        args = "";
        print("\r\nProgramm beendet, Code "); print_hex(exec_code()); print("\r\n");
    }
}
