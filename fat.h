// Retro-DOS
// fat.h

#pragma once
#include <stdint.h>

#define FREE_UNKNOWN 0xFFFFFFFF

// eine FAT32-Partition auf einem Gerät
struct volume {
    int      dev;               // Gerätenummer für das BIOS
    uint32_t fat_start;         // erster Block der FAT
    uint32_t data_start;        // Block von Cluster 2
    uint32_t root_cluster;      // Beginn des Hauptverzeichnisses
    uint32_t cluster_size;      // Blöcke pro Cluster, 0 = nicht belegt
    uint32_t cluster_count;     // Zahl der Cluster
    uint32_t info_block;        // FSInfo, nennt die freien Cluster
    uint32_t fat_size;          // Blöcke einer FAT
    uint32_t fat_count;         // Zahl der FAT-Kopien
    uint32_t free;              // freie Cluster, FREE_UNKNOWN = zählen
    uint32_t next_free;         // ab hier nach freien Clustern suchen
    uint32_t mount;             // bei jedem Einbinden anders, 0 = weg
};

// Steht in diesem Block der Bootsektor eines FAT32?
int  fat_is_boot(const uint8_t *block);
// Partition einbinden, die bei Block start beginnt, 0 = in Ordnung
int  fat_mount(struct volume *v, int dev, uint32_t start);

#define FAT_NAME_SIZE 256       // 255 Zeichen und Ende-Null

#define ATTR_READONLY 0x01
#define ATTR_HIDDEN 0x02
#define ATTR_SYSTEM 0x04
#define ATTR_LABEL  0x08        // Datenträgername
#define ATTR_DIR    0x10
#define ATTR_ARCHIVE 0x20       // seit der letzten Sicherung geändert
#define ATTR_LFN    0x0F        // Teil eines langen Namens

// Position in einem Verzeichnis
struct dir_pos {
    uint32_t cluster;           // 0 = Ende erreicht
    uint32_t index;             // Eintrag innerhalb des Clusters
};

// ein Verzeichniseintrag, Namen in CP437
struct fat_entry {
    char     name[FAT_NAME_SIZE];   // langer Name, sonst der kurze
    char     short_name[13];        // immer 8.3, z. B. "EINLA~1.TXT"
    uint8_t  attr;
    uint32_t cluster;               // erster Cluster
    uint32_t size;                  // Größe in Bytes
    uint16_t date;                  // Jahr-1980, Monat, Tag (7/4/5 Bits)
    uint16_t time;                  // Stunde, Minute, Sekunde/2 (5/6/5)
    struct dir_pos start;           // hier beginnt er, mit langem Namen
    struct dir_pos pos;             // Platz des kurzen Eintrags
    uint32_t slots;                 // belegte Plätze zu 32 Bytes
};

// Verzeichnis ab Cluster dir durchlaufen: fat_first, dann fat_next, bis 0 kommt
void fat_first(uint32_t dir, struct dir_pos *p);
int  fat_next(const struct volume *v, struct dir_pos *p, struct fat_entry *f);

// Vergleiche ohne Unterschied von Groß- und Kleinschreibung
int same_name(const char *a, const char *b);
int match_name(const char *pattern, const char *name);     // mit * und ?

void     fat_label(const struct volume *v, char *label);    // 12 Bytes
uint32_t fat_free(struct volume *v);                        // freie Cluster

// Datei oder Verzeichnis im Verzeichnis dir suchen, 0 = gefunden.
// Passt der lange oder der kurze Name, zählt es als Treffer
int fat_find(const struct volume *v, uint32_t dir, const char *name,
             struct fat_entry *f);
// ganze Datei nach dst lesen, 0 = in Ordnung
int fat_read(const struct volume *v, const struct fat_entry *f, void *dst);

// Zum Lesen in Stücken: merkt sich, bei welchem Cluster wir sind,
// damit nicht jedes Mal die ganze Kette durchlaufen wird
struct fat_cursor {
    uint32_t first;             // erster Cluster der Datei
    uint32_t size;              // Größe in Bytes
    uint32_t cluster;           // aktueller Cluster, 0 = noch keiner
    uint32_t index;             // der wievielte er in der Kette ist
};

void fat_open(struct fat_cursor *c, const struct fat_entry *f);
// höchstens n Bytes ab Position pos lesen, liefert die Anzahl,
// 0 = Ende der Datei, -1 = Fehler
int64_t fat_read_at(const struct volume *v, struct fat_cursor *c,
                    uint32_t pos, void *dst, uint64_t n);

// Ab hier wird geschrieben. Ergebnis 0 = in Ordnung, sonst ERR_...

// neuen Eintrag im Verzeichnis dir anlegen, mit langem und kurzem Namen
int fat_create(struct volume *v, uint32_t dir, const char *name,
               uint8_t attr, struct fat_entry *f);
// neues Verzeichnis mit den Einträgen "." und ".." anlegen
int fat_mkdir(struct volume *v, uint32_t dir, const char *name);
// 0 = Verzeichnis ist leer, sonst ERR_NOT_EMPTY
int fat_empty(const struct volume *v, uint32_t dir);
// Eintrag umbenennen, auch in ein anderes Verzeichnis dir
int fat_rename(struct volume *v, const struct fat_entry *old,
               uint32_t dir, const char *name);
// Eintrag löschen und seine Cluster freigeben
int fat_delete(struct volume *v, const struct fat_entry *f);
// Cluster, Größe und Zeit in den Eintrag schreiben
int fat_update(struct volume *v, const struct fat_entry *f);
// Cluster einer Kette freigeben
int fat_release(struct volume *v, uint32_t first);
// n Bytes ab Position pos schreiben, die Datei wächst dabei.
// Liefert die Anzahl, weniger als n = Datenträger voll
int64_t fat_write_at(struct volume *v, struct fat_cursor *c,
                     uint32_t pos, const void *src, uint64_t n);
// Zahl der freien Cluster in den FSInfo-Block schreiben
int fat_flush(struct volume *v);
