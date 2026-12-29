// Retro-DOS
// complete.h: Namen von Dateien und Verzeichnissen ergänzen

#pragma once

#define WORD_SIZE 256

// Was ergänzt wird. Bleibt gleich, solange nur Tab gedrückt wird
struct completion {
    int  start;                 // hier beginnt das Wort in der Zeile
    int  only_dirs;
    char word[WORD_SIZE];       // wie getippt, ohne Anführungszeichen
    char name[WORD_SIZE];       // zuletzt gefundener Name, leer = noch keiner
};

// Wort suchen, das vor Position cursor in der Zeile steht
void complete_begin(struct completion *c, const char *text, int cursor);
// Nächsten passenden Namen in der Reihenfolge des Alphabets nehmen, mit
// direction = -1 den vorigen. out bekommt, was statt des Wortes in die
// Zeile gehört, und hat Platz für size Zeichen. 0 = gefunden
int  complete_next(struct completion *c, int direction, char *out, int size);
