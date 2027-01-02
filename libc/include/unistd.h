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
#include <sys/types.h>

#include <getopt.h>

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define F_OK 0
#define X_OK 1
#define W_OK 2
#define R_OK 4

// fork() returns twice, as in Unix. But only one program runs at a time: first the child, to
// its end, and then the parent. So a pipe has to be written before it is read, and two
// processes cannot talk to each other. Files and network connections are shared
pid_t fork(void);
pid_t getpid(void);
pid_t getppid(void);                    // 0 = not created by fork()
int   pipe(int handles[2]);             // [0] for reading, [1] for writing
int   dup2(int from, int to);           // to = 0, 1 or 2

// Start another program and end with its exit code. They only return after an error. An
// argument cannot contain quotation marks
int execv(const char *path, char *const argv[]);
int execve(const char *path, char *const argv[], char *const env[]);

unsigned sleep(unsigned seconds);
int      usleep(unsigned micros);

#ifdef __cplusplus
}
#endif
