// Retro-DOS
// names.h: Dateinamen und Zeiten für Packprogramme

#pragma once
#include <stdint.h>
#include <time.h>

// ---- Dateien suchen ----

struct found {
    char    *path;              // zum Öffnen
    int      skip;              // so viele Zeichen gehören nicht in das Archiv
    uint8_t  attr;              // FA_...
    uint16_t date, time;
    uint32_t size;
};

struct names {
    struct found *list;
    int count, room;
};

// Alle passenden Dateien anhängen, base ist das Verzeichnis, von dem aus
// gesucht wird, oder "". Mit recurse auch Verzeichnisse und ihren Inhalt.
// Liefert die Zahl der Funde, -1 = zu wenig Speicher
int  names_find(struct names *n, const char *base, const char *pattern,
                int recurse);

// ---- Namen umwandeln ----

#define ARCHIVE_NAME 1024       // Platz für einen Namen im Archiv

// "spiele\\größe.txt" -> "spiele/größe.txt" in UTF-8
void name_to_archive(char *dst, const char *path);
// und zurück, unter FAT verbotene Zeichen werden zu _. utf8 = 0: Name ist in
// CP437, -1 = nicht bekannt. 0 = in Ordnung, -1 = führt aus dem Verzeichnis
// heraus oder ist zu lang
int  name_from_archive(char *dst, int size, const char *name, int utf8);
// Passt ein Name im Archiv zu einem Muster? Ein Verzeichnis trifft auch
// seinen Inhalt
int  name_matches(const char *pattern, const char *name);
// letzter Teil eines Pfads
const char *name_last(const char *path);
// Zeigen zwei Pfade auf dieselbe Datei?
int  name_same_file(const char *a, const char *b);

// alle Verzeichnisse bis vor den letzten Teil anlegen
void make_parents(const char *path);

// ---- Zeiten ----

// Archive rechnen in Sekunden seit 1970 und nach UTC. DOS kennt keine
// Zeitzone, wir nehmen darum an, dass beides dasselbe ist
time_t time_from_fat(uint16_t date, uint16_t time);
void   time_to_fat(time_t t, uint16_t *date, uint16_t *time);
