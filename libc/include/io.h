// Retro-DOS, C-Bibliothek
#pragma once
#include <sys/types.h>

int unlink(const char *path);
int isatty(int handle);                     // 1 = Tastatur oder Bildschirm
int access(const char *path, int mode);     // 0 = vorhanden, 2 = beschreibbar

// Dateien ohne Puffer, geöffnet mit open aus fcntl.h
ssize_t read(int handle, void *buf, size_t n);
ssize_t write(int handle, const void *buf, size_t n);
off_t   lseek(int handle, off_t offset, int from);  // SEEK_... aus stdio.h
int     close(int handle);
