// Retro-DOS
// main.c

#include <stdint.h>
#include "bios.h"
#include "bdos.h"

#define OS_NAME "Retro DOS"
#define OS_VERSION "0.1"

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


static int equal(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

// Ausgabe für Programme, geht über das BDOS
static void out(const char *s)
{
    bdos_call(0x09, (uint64_t)s);
}

// erstes Wort abtrennen und klein schreiben,
// liefert den Rest der Zeile
static char *split(char *s)
{
    while (*s && *s != ' ') {
        if (*s >= 'A' && *s <= 'Z')
            *s += 'a' - 'A';
        s++;
    }
    if (*s)
        *s++ = 0;
    while (*s == ' ')
        s++;
    return s;
}

// Kommandointerpreter: kennt nur das BDOS, nicht das BIOS
static uint64_t program(void)
{
    uint8_t buf[2 + 64];

    for (;;) {
        out("A>");
        buf[0] = 64;
        bdos_call(0x0A, (uint64_t)buf);

        char *cmd = (char *)&buf[2];
        while (*cmd == ' ')             // Leerzeichen am Anfang
            cmd++;
        char *args = split(cmd);

        if (*cmd == 0) {
            continue;                   // leere Zeile
        } else if (equal(cmd, "exit")) {
            return 0;
        } else if (equal(cmd, "ver")) {
            out(OS_NAME " " OS_VERSION "\r\n");
        } else if (equal(cmd, "echo")) {
            out(args);
            out("\r\n");
        } else {
            out("Unbekannter Befehl: ");
            out(cmd);
            out("\r\n");
        }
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


