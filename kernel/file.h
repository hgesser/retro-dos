// Retro-DOS
// file.h: geöffnete Dateien

#pragma once
#include <stdint.h>

// Alle Funktionen liefern bei Fehlern einen negativen Wert (ERR_...)
int     file_open(const char *path, int mode);          // Handle
int     file_create(const char *path, int attr);        // neu oder geleert
int     file_delete(const char *path);
int     file_rename(const char *from, const char *to);  // auch Verzeichnisse
int     file_set_attr(const char *path, int attr);      // auch Verzeichnisse
int     dir_create(const char *path);
int     dir_delete(const char *path);                   // nur leere
int     file_close(int handle);
int     file_set_time(int handle, uint16_t date, uint16_t time);
int64_t file_read(int handle, void *buf, uint64_t n);   // gelesene Bytes
int64_t file_write(int handle, const void *buf, uint64_t n);
int64_t file_seek(int handle, int64_t offset, int from);    // neue Position

// Umleitung: die Handles 0 bis 2 des laufenden Programms zeigen auf die
// Konsole oder auf eine offene Datei
int     file_redirect(int handle, int nr);      // liefert die alte Zuordnung
int     file_is_console(int handle);
void    file_inherit(unsigned level);           // vom Aufrufer übernehmen

// Der Datenträger ist weg: seine Dateien liefern nur noch Fehler
struct volume;
void    file_forget(const struct volume *v);

// alle Dateien schließen, die ein Programm offen gelassen hat
void    file_close_all(unsigned owner);
