// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fork.h: two copies of a program, one after the other, see fork.c

#pragma once
#include <stdint.h>
#include "bdos.h"

#define FORKS 15                        // that many copies of a program in each other

// Function 132h. 0 or ERR_..., the results for the program are in f
int fork_start(struct frame *f);
// How many copies of the running program wait for it? 0 = it is the first one
unsigned fork_depth(void);
unsigned fork_depth_of(unsigned level);
// End the running program or its copy
[[noreturn]] void program_end(uint64_t code);

// vectors.S
void fp_save(void *to);                 // 528 bytes, divisible by 16
void fp_load(const void *from);
[[noreturn]] void resume_user(struct frame *f);     // f is where the exception has put it
