// Retro-DOS
// more.c: Text seitenweise anzeigen
//
// more Datei   oder   dir | more
// Leertaste = nächste Seite, Enter = nächste Zeile, q oder Esc = Ende

#include "util.h"

#define ROWS    29              // der Bildschirm hat 30, eine für die Meldung
#define COLUMNS 80

static struct reader reader;

// Auf eine Taste warten. Handle 0 ist meist umgeleitet, darum legen wir
// es kurz auf die Tastatur zurück
static char wait_key(void)
{
    out_err("-- Fortsetzung --");
    int64_t old = bdos_call2(0x46, HANDLE_IN, HANDLE_IN);
    char c = bdos_call(0x08, 0);
    bdos_call2(0x46, old, HANDLE_IN);
    out_err("\r                 \r");
    return c;
}

uint64_t dos_main(const char *args)
{
    char name[PATH_SIZE], text[256];
    int used = 0, column = 0, left = ROWS, last = 0, c;

    word(name, sizeof name, args);
    int64_t handle = open_input("more", name);
    if (handle < 0) return 1;
    reader_start(&reader, handle);

    while ((c = read_char(&reader)) >= 0) {
        // Zeilenende vom Mac: \n ohne \r
        if (c == '\n' && last != '\r') text[used++] = '\r';
        last = c;
        if (c == '\t') {
            do {
                text[used++] = ' ';
                column++;
            } while (column % 8 != 0);
        } else {
            text[used++] = c;
            if (c == '\r') column = 0;
            else if (c != '\n') column++;
        }
        if (c == '\n' || column >= COLUMNS) {   // eine Bildschirmzeile voll
            column = 0;
            left--;
        }
        if (left > 0 && used < 200) continue;

        bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
        used = 0;
        if (left <= 0) {
            c = read_char(&reader);             // kommt überhaupt noch etwas?
            if (c < 0) break;
            reader.pos--;
            char key = wait_key();
            if (key == 'q' || key == 'Q' || key == 0x1B) return 0;
            left = key == '\r' ? 1 : ROWS;
        }
    }
    bdos_call3(0x40, HANDLE_OUT, (uint64_t)text, used);
    if (column > 0) out("\r\n");
    return 0;
}
