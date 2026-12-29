// Retro-DOS
// zip.h: Aufbau von ZIP-Dateien, für zip und unzip
//
// Vor jeder Datei steht ein kurzer Kopf, am Ende der ZIP-Datei ein
// Verzeichnis mit allen Angaben und zuletzt dessen Ort

#pragma once
#include <stdint.h>

#define ZIP_LOCAL   0x04034B50  // damit beginnt der Kopf vor einer Datei
#define ZIP_CENTRAL 0x02014B50  // ein Eintrag im Verzeichnis
#define ZIP_END     0x06054B50  // das Ende

#define ZIP_LOCAL_SIZE   30     // feste Teile in Bytes
#define ZIP_CENTRAL_SIZE 46
#define ZIP_END_SIZE     22

#define ZIP_STORED  0           // Verfahren
#define ZIP_DEFLATE 8
#define ZIP_BZIP2   12
#define ZIP_XZ      95

#define ZIP_ENCRYPTED 0x0001    // Eigenschaften
#define ZIP_UTF8      0x0800

struct zip_entry {
    uint16_t flags, method, time, date;
    uint32_t crc;
    uint32_t packed, size;      // Größe gepackt und entpackt
    uint32_t attr;              // unten die Attribute von DOS
    uint32_t offset;            // hier steht der Kopf vor der Datei
    char    *name;              // wie im Archiv, meist UTF-8
    uint8_t *extra;             // Zusätze anderer Programme und Kommentar,
    uint16_t extra_size, comment_size;  // geben wir unverändert weiter
    uint16_t made_by, needs;
    int      deleted;           // nur für zip
};

struct zip {
    struct zip_entry *list;
    int count, room;
};

#define ZIP_BAD    -1           // kein ZIP oder beschädigt
#define ZIP_BIG    -2           // ZIP64, können wir nicht
#define ZIP_MEMORY -3

const char *zip_error(int error);

// Verzeichnis einer offenen Datei lesen, 0 = in Ordnung
int  zip_read(int handle, struct zip *z);
struct zip_entry *zip_add(struct zip *z);       // neuer leerer Eintrag
// Beginn der Daten eines Eintrags, -1 = beschädigt
int64_t zip_data(int handle, const struct zip_entry *e);
// Köpfe schreiben, liefern 0 = in Ordnung
int  zip_write_local(int handle, const struct zip_entry *e);
int  zip_write_end(int handle, const struct zip *z);
