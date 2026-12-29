// Retro-DOS, C-Bibliothek
// dirent.h: Verzeichnisse lesen wie unter Unix, siehe auch dir.h
#pragma once

struct dirent {
    char d_name[256];
};

typedef struct __dir DIR;

DIR           *opendir(const char *path);   // NULL = Fehler
struct dirent *readdir(DIR *d);             // NULL = Ende
int            closedir(DIR *d);
