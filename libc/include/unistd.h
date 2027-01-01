// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// unistd.h: Unix programs look here for what is elsewhere in DOS
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <dir.h>
#include <io.h>
#include <stdlib.h>

#include <getopt.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

static inline int getpid(void) { return 1; }     // there is only one process
unsigned sleep(unsigned seconds);
int      usleep(unsigned micros);

#ifdef __cplusplus
}
#endif
