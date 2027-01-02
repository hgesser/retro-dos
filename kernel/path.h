// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// path.h: drives and paths

#pragma once
#include <stdint.h>
#include "bdos.h"
#include "fat.h"

// a directory on a drive
struct location {
    int            drive;           // 0 = A:, 1 = B:, ...
    struct volume *volume;
    uint32_t       dir;             // first cluster of the directory
    char           path[PATH_SIZE]; // "games\old", empty = root directory
};

#define MAX_DRIVES 26

// Turn the FAT32 starting at block start into a drive, 0 = OK
int  drive_mount(int drive, int dev, uint32_t start);
void drive_unmount(int drive);
struct volume *get_drive(int drive);    // 0 = does not exist
struct volume *find_volume(uint32_t mount);     // 0 = no longer there

int get_current_drive(void);
int set_current_drive(int drive);       // 0 = OK

// Follows the path up to the last part, *last points to that. 0 = OK, -2 = no
// such drive, -3 = path not found
int path_walk(const char *path, struct location *l, const char **last);
// Find the file or directory of a path, 0 = found
int path_find(const char *path, struct location *l, struct fat_entry *f);
// The same for a program, also through links, see program.h
int program_find(const char *name, struct location *l, struct fat_entry *f);

// Is dir the directory top or inside it?
int path_inside(const struct volume *v, uint32_t dir, uint32_t top);
// Is dir the current directory of a drive, for any core, or does it contain it?
int path_in_use(const struct volume *v, uint32_t dir);

// Core n gets the current directories of this core
void path_inherit(unsigned n);
// Remember all current directories of this core in a buffer of this size
unsigned path_state_size(void);
void path_save(void *to);
void path_restore(const void *from);
void path_reset(void);                          // root directory of all drives
int path_change(const char *path);              // set current directory
int path_current(int drive, char *buf);         // and get it
int path_full(const char *path, char *buf);     // "x" -> "A:\games\x"
