// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// names.h: file names and times for archive programs

#pragma once
#include <stdint.h>
#include <time.h>

// ---- Finding files ----

struct found {
    char    *path;              // for opening
    int      skip;              // this many characters do not go into the
                                // archive
    uint8_t  attr;              // FA_...
    uint16_t date, time;
    uint32_t size;
};

struct names {
    struct found *list;
    int count, room;
};

// Append all matching files, base is the directory to search from, or "". With
// recurse also directories and their content. Returns the number found, -1 =
// not enough memory
int  names_find(struct names *n, const char *base, const char *pattern,
                int recurse);

// ---- Converting names ----

#define ARCHIVE_NAME 1024       // room for a name in the archive

// "games\\größe.txt" -> "games/größe.txt" in UTF-8
void name_to_archive(char *dst, const char *path);
// and back, characters forbidden in FAT become _. utf8 = 0: name is in CP437,
// -1 = unknown. 0 = OK, -1 = leads out of the directory or is too long
int  name_from_archive(char *dst, int size, const char *name, int utf8);
// Does a name in the archive match a pattern? A directory also matches its
// content
int  name_matches(const char *pattern, const char *name);
// last part of a path
const char *name_last(const char *path);
// Do two paths point to the same file?
int  name_same_file(const char *a, const char *b);

// create all directories up to the last part
void make_parents(const char *path);

// ---- Times ----

// Archives count in seconds since 1970 and in UTC. DOS knows no time zone, so
// we assume that both are the same
time_t time_from_fat(uint16_t date, uint16_t time);
void   time_to_fat(time_t t, uint16_t *date, uint16_t *time);
