// Retro-DOS
// util.h: Hilfsfunktionen für Programme, die Text verarbeiten

#pragma once
#include <stdint.h>
#include "bdos.h"

void out(const char *s);                // Ausgabe, umleitbar
void out_err(const char *s);            // Meldungen, immer auf den Bildschirm

// nächstes Wort nach dst kopieren (höchstens size Bytes), liefert den
// Rest der Zeile. "..." hält Leerzeichen zusammen
const char *word(char *dst, int size, const char *s);
int  equal(const char *a, const char *b);   // ohne Groß und Klein
char lower(char c);                         // auch Umlaute (CP437)
void out_num(unsigned n);

// Datei öffnen, "" = Eingabe des Programms. Meldet Fehler selbst
int64_t open_input(const char *program, const char *name);

// zeilenweise lesen
struct reader {
    int64_t handle;
    int     pos, size;
    char    buf[4096];
};
void reader_start(struct reader *r, int64_t handle);
int  read_char(struct reader *r);           // -1 = Ende
// Zeile ohne Zeilenende, liefert die Länge, -1 = Ende.
// Längere Zeilen kommen in mehreren Stücken
int  read_text_line(struct reader *r, char *line, int size);
