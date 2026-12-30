// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// program.h: header of a program file. tools/crt0.S creates it, the kernel
// checks it before starting the program

#pragma once
#include <stdint.h>

#define PROGRAM_MAGIC   "RETRODOS"
#define PROGRAM_VERSION 1       // increase when old programs no longer
                                // run, also in crt0.S

struct program_header {
    uint32_t jump;              // jump over the header, execution starts here
    char     magic[8];
    uint32_t version;
    uint32_t file_size;         // the file is at least this long
    uint32_t memory_size;       // plus the uninitialized variables
    uint32_t reserved[2];       // 0
};
