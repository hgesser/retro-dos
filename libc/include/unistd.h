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

// Start another program and end with its exit code. They only return after an error. The
// name can do without .com, .exe or .bat. Those with p look in the current directory and in
// PATH. Arguments with quotation marks only reach programs with this C library. Only the
// handles 0 to 2 are passed on
int execv(const char *path, char *const argv[]);
int execve(const char *path, char *const argv[], char *const env[]);
int execvp(const char *name, char *const argv[]);
int execl(const char *path, const char *arg0, ...);         // ends with NULL
int execlp(const char *name, const char *arg0, ...);

int getdtablesize(void);                // that many handles

unsigned sleep(unsigned seconds);
int      usleep(unsigned micros);

#ifdef __cplusplus
}
#endif
