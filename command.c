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

// ".com" anhängen, wenn kein Punkt im Namen steht
static void com_name(char *dst, const char *src)
{
    int dot = 0;
    while (*src) {
        if (*src == '.') dot = 1;
        *dst++ = *src++;
    }
    if (!dot)
        for (src = ".com"; *src; )
            *dst++ = *src++;
    *dst = 0;
}

// Kommandointerpreter: kennt nur das BDOS, nicht das BIOS
uint64_t main(void)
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
            char name[64 + 4];
            com_name(name, cmd);
            if (bdos_call2(0x4B, (uint64_t)name, (uint64_t)args) != 0) {
                out("Unbekannter Befehl: ");
                out(cmd);
                out("\r\n");
            }
        }
    }
}
