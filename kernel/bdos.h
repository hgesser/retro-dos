// Retro-DOS
// bdos.h

#pragma once
#include <stdint.h>
#include "devices.h"

// Reihenfolge muss zu vectors.S passen
struct frame {
    uint64_t x[31];
    uint64_t elr;
    uint64_t spsr;
    uint64_t pad;           // Stack bleibt durch 16 teilbar
};

void bdos(struct frame *f);

// Fehler, als negative Rückgabewerte
#define ERR_NOT_FOUND -1        // Datei nicht gefunden, Lesefehler
#define ERR_DRIVE     -2        // Laufwerk fehlt
#define ERR_PATH      -3        // Pfad nicht gefunden
#define ERR_TOO_MANY  -4        // zu viele offene Dateien
#define ERR_ACCESS    -5        // Zugriff verweigert
#define ERR_HANDLE    -6        // Handle ist nicht offen
#define ERR_SEEK      -7        // ungültige Position
#define ERR_NAME      -8        // ungültiger Dateiname
#define ERR_FULL      -9        // Datenträger voll
#define ERR_EXISTS    -10       // Name ist schon vergeben
#define ERR_NOT_EMPTY -11       // Verzeichnis ist nicht leer
#define ERR_CURRENT   -12       // ist ein aktuelles Verzeichnis
#define ERR_DEVICE    -13       // Quelle und Ziel auf zwei Laufwerken
#define ERR_INVALID   -14       // Datum oder Uhrzeit gibt es nicht
#define ERR_BREAK     -15       // mit Strg-C abgebrochen

#define ERR_END       -16       // Ende der umgeleiteten Eingabe
#define ERR_FORMAT    -17       // kein Programm für Retro-DOS, beschädigt
#define ERR_VERSION   -18       // Programm braucht ein neueres Retro-DOS
#define ERR_MEMORY    -19       // zu wenig Speicher für das Programm

#define PROG_MAX      8         // so viele Programme passen in den Speicher

#define CTRL_C        0x03
#define CTRL_Z        0x1A      // Ende einer Eingabe
#define EXIT_BREAK    255       // Rückgabewert nach Strg-C

// Werte für Funktion 33h
#define BREAK_QUERY   0         // wurde Strg-C gedrückt?
#define BREAK_HANDLE  1         // ab jetzt selbst behandeln, nicht beenden
#define BREAK_CLEAR   2         // erledigt

// Umgebungsvariablen: "NAME=Wert", jeweils mit 0 am Ende, dann noch eine 0.
// Jedes Programm bekommt eine eigene Kopie, dos_main(args, env).
// Wie bei DOS folgen dahinter die Bytes 1 und 0 und dann der volle Pfad
// des Programms
#define ENV_SIZE      4096

// Datum und Uhrzeit für die Funktionen 2Ah bis 2Dh
struct date_time {
    uint16_t year;              // 1980 bis 2099
    uint8_t  month, day;
    uint8_t  weekday;           // 0 = Sonntag
    uint8_t  hour, minute, second, hundredth;
};

// Diese Handles sind immer offen
#define HANDLE_IN     0         // Tastatur
#define HANDLE_OUT    1         // Bildschirm
#define HANDLE_ERR    2         // Bildschirm, für Fehlermeldungen

#define OPEN_READ     0         // Modus für Funktion 3Dh
#define OPEN_WRITE    1
#define OPEN_BOTH     2

#define SEEK_FROM_START 0       // Bezugspunkt für Funktion 42h
#define SEEK_FROM_POS   1
#define SEEK_FROM_END   2

#define PATH_SIZE 260           // längster Pfad mit Ende-Null

// Funktion 36h: x0 = Laufwerk (0 = aktuelles, 1 = A:, ...), x1 = Zeiger
struct drive_info {
    char     label[12];         // Datenträgername, kann leer sein
    uint64_t total;             // Größe in Bytes
    uint64_t free;              // davon frei
};

#define FILE_HIDDEN 0x02
#define FILE_DIR    0x10

// Funktionen 4Eh (x0 = Muster, x1 = Zeiger) und 4Fh (x0 = Zeiger)
// liefern 0 = gefunden, -1 = nichts mehr, -2 = kein solches Laufwerk,
// -3 = Pfad nicht gefunden
struct find_data {
    // Merkzettel für das BDOS
    uint32_t mount;             // welcher Datenträger, siehe fat.h
    uint32_t reserved;
    uint32_t cluster, index;
    char     pattern[128];
    // Ergebnis
    char     name[256];         // langer Name, sonst der kurze
    char     short_name[13];
    uint8_t  attr;
    uint16_t date;              // Jahr-1980, Monat, Tag (7/4/5 Bits)
    uint16_t time;              // Stunde, Minute, Sekunde/2 (5/6/5)
    uint32_t size;
};

// Aufruf aus einem Programm: Nummer in x8, Parameter in x0
static inline uint64_t bdos_call(uint64_t nr, uint64_t arg)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}

// dasselbe mit zwei Parametern, x0 und x1
static inline uint64_t bdos_call2(uint64_t nr, uint64_t arg0, uint64_t arg1)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg0;
    register uint64_t x1 asm("x1") = arg1;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1) : "memory");
    return x0;
}

// ... und mit dreien
static inline uint64_t bdos_call3(uint64_t nr, uint64_t arg0, uint64_t arg1,
                                  uint64_t arg2)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg0;
    register uint64_t x1 asm("x1") = arg1;
    register uint64_t x2 asm("x2") = arg2;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
    return x0;
}

char read_key(void);            // auf eine Taste warten
int  key_or_message(void);            // dasselbe, 0 = eine Meldung liegt bereit
char next_sequence_key(void);   // nächstes Zeichen einer ESC-Folge, 0 = Ende
// Zeile eingeben (line.c), in COMMAND.COM auch mit früheren Zeilen und
// Ergänzen von Namen. 0 = in Ordnung, ERR_BREAK
int read_line(uint8_t *buf, int in_shell);
uint64_t run_user(uint64_t entry, uint64_t stack_top, const char *args,
                  const char *env);
// env = Umgebungsvariablen, 0 = die des Aufrufers. Liefert 0 = Programm
// lief, sonst ERR_...
int exec(const char *name, const char *args, const char *env);
uint64_t exec_code(void);
unsigned exec_level(void);     // Zahl der geladenen Programme
int *exec_handles_break(void); // Programm behandelt Strg-C selbst
[[noreturn]] void exit_user(uint64_t code);

