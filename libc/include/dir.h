// Retro-DOS, C-Bibliothek
// dir.h: Verzeichnisse und Pfade, Namen wie bei Turbo C

#pragma once
#include <stdint.h>
#include "bdos.h"

#define MAXPATH  PATH_SIZE
#define MAXDRIVE 3
#define MAXDIR   PATH_SIZE
#define MAXFILE  256                // lange Namen, nicht nur 8.3
#define MAXEXT   256

#define FA_RDONLY 0x01
#define FA_HIDDEN 0x02
#define FA_SYSTEM 0x04
#define FA_DIREC  0x10
#define FA_ARCH   0x20

struct ffblk {
    unsigned char  ff_attrib;
    unsigned short ff_ftime, ff_fdate;
    long           ff_fsize;
    char           ff_name[256];
    int            ff_wanted;       // Attribute aus findfirst
    struct find_data ff_data;
};

// Verzeichnisse und Verstecktes nur, wenn attr sie nennt. 0 = gefunden
int findfirst(const char *pattern, struct ffblk *f, int attr);
int findnext(struct ffblk *f);

// Pfad zerlegen und zusammensetzen
#define WILDCARDS 0x01
#define EXTENSION 0x02
#define FILENAME  0x04
#define DIRECTORY 0x08
#define DRIVE     0x10
int  fnsplit(const char *path, char *drive, char *dir, char *name, char *ext);
void fnmerge(char *path, const char *drive, const char *dir,
             const char *name, const char *ext);

int   getdisk(void);                // 0 = A:
int   setdisk(int drive);           // liefert die Zahl der Laufwerke
char *getcwd(char *buf, int size);  // mit Laufwerk, "A:\DOS"
int   chdir(const char *path);
int   mkdir(const char *path);
int   rmdir(const char *path);
int   setattr(const char *path, int attr);  // FA_..., auch für Verzeichnisse
