// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// sys/wait.h: how the children of fork() have ended
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>

#define WNOHANG   1                 // makes no difference: all children have ended
#define WUNTRACED 2

// After Ctrl-C or a crash the exit code is 255. There are no signals between programs
#define WIFEXITED(status)   (((status) & 127) == 0)
#define WEXITSTATUS(status) ((status) >> 8 & 255)
#define WIFSIGNALED(status) (((status) & 127) != 0)
#define WTERMSIG(status)    ((status) & 127)
#define WIFSTOPPED(status)  0
#define WSTOPSIG(status)    0

// Return the number of the child, or -1 and ECHILD if there is none
pid_t wait(int *status);
pid_t waitpid(pid_t pid, int *status, int options);     // pid = -1: any

#ifdef __cplusplus
}
#endif
