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

// A file can also be a link to another program: one line of text, for example in ls.com
//     #!link busybox.com
// The name is seen from the directory of the link, or has a drive or begins with a slash. The
// program sees the name of the link as its own, and so knows what it was started for
#define LINK_MAGIC "#!link "

// Names of functions and lines of the source may follow at file_size. TCC writes them
// (libs/tinycc/tccretro.c), crash.c reads them after a crash. All addresses are those of a
// program that is loaded at PROGRAM_LINKED, and both lists are sorted by them
#define PROGRAM_LINKED 0x200000UL
#define DEBUG_MAGIC    "RDDEBUG1"

struct debug_header {
    char     magic[8];
    uint32_t functions;         // that many struct debug_function follow
    uint32_t lines;             // then that many struct debug_line
    uint32_t strings;           // then that many bytes with the names, each ends with 0
    uint32_t reserved;          // 0
};
struct debug_function { uint32_t address, name; };
struct debug_line     { uint32_t address, file, line; };     // line 0 = not known from here

// The place of a program in memory
struct slot { uint64_t base, size; };
const struct slot *exec_slot(void);             // of the one that is running

// Show what happened, and end the program
struct frame;
void crash(uint64_t nr, struct frame *f, uint64_t esr, uint64_t far);
