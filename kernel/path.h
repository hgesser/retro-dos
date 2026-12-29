// Retro-DOS
// path.h: Laufwerke und Pfade

#pragma once
#include <stdint.h>
#include "bdos.h"
#include "fat.h"

// ein Verzeichnis auf einem Laufwerk
struct location {
    int            drive;           // 0 = A:, 1 = B:, ...
    struct volume *volume;
    uint32_t       dir;             // erster Cluster des Verzeichnisses
    char           path[PATH_SIZE]; // "spiele\alt", leer = Hauptverzeichnis
};

#define MAX_DRIVES 26

// FAT32 ab Block start zu einem Laufwerk machen, 0 = in Ordnung
int  drive_mount(int drive, int dev, uint32_t start);
void drive_unmount(int drive);
struct volume *get_drive(int drive);    // 0 = nicht vorhanden
struct volume *find_volume(uint32_t mount);     // 0 = nicht mehr da

int get_current_drive(void);
int set_current_drive(int drive);       // 0 = in Ordnung

// Folgt dem Pfad bis vor den letzten Teil, *last zeigt auf diesen.
// 0 = in Ordnung, -2 = Laufwerk fehlt, -3 = Pfad nicht gefunden
int path_walk(const char *path, struct location *l, const char **last);
// Datei oder Verzeichnis zu einem Pfad suchen, 0 = gefunden
int path_find(const char *path, struct location *l, struct fat_entry *f);

// Ist dir das Verzeichnis top oder liegt es darin?
int path_inside(const struct volume *v, uint32_t dir, uint32_t top);
// Ist oder enthält dir das aktuelle Verzeichnis eines Laufwerks?
int path_in_use(const struct volume *v, uint32_t dir);

int path_change(const char *path);              // aktuelles Verzeichnis setzen
int path_current(int drive, char *buf);         // und abfragen
int path_full(const char *path, char *buf);     // "x" -> "A:\spiele\x"
