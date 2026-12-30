// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

#define P_WAIT 0                    // there is nothing else

// Start a program by its full path. The list begins with argv[0] and ends with
// NULL. Returns the exit code, -1 = not found
int spawnl(int mode, const char *program, const char *arg0, ...);

// The same with one line of parameters. env as for the BDOS function 4Bh.
// Programs for MS-DOS run in the emulator tools/x86. Returns 0 or ERR_...
int64_t run_program(const char *path, const char *args, const char *env);

#ifdef __cplusplus
}
#endif
