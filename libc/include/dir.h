// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// dir.h: directories and paths, names as in Turbo C

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#include "bdos.h"

#define MAXPATH  PATH_SIZE
#define MAXDRIVE 3
#define MAXDIR   PATH_SIZE
#define MAXFILE  256                // long names, not just 8.3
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
    int            ff_wanted;       // attributes from findfirst
    struct find_data ff_data;
};

// Directories and hidden files only if attr names them. 0 = found
int findfirst(const char *pattern, struct ffblk *f, int attr);
int findnext(struct ffblk *f);

// Take a path apart and put it together
#define WILDCARDS 0x01
#define EXTENSION 0x02
#define FILENAME  0x04
#define DIRECTORY 0x08
#define DRIVE     0x10
int  fnsplit(const char *path, char *drive, char *dir, char *name, char *ext);
void fnmerge(char *path, const char *drive, const char *dir,
             const char *name, const char *ext);

int   getdisk(void);                // 0 = A:
int   setdisk(int drive);           // returns the number of drives
char *getcwd(char *buf, int size);  // with drive, "A:\DOS"
int   chdir(const char *path);
int   (mkdir)(const char *path, ...);    // Unix adds permissions, they do not matter here
int   rmdir(const char *path);
int   setattr(const char *path, int attr);  // FA_..., also for directories

#ifdef __cplusplus
}
#endif
