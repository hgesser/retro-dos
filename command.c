// Retro-DOS
// command.c

#include <stdint.h>
#include "bdos.h"

#define OS_NAME "Retro DOS"
#define OS_VERSION "0.1"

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
uint64_t program(void)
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
