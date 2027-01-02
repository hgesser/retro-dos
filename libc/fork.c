// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// fork.c: processes as in Unix, with one difference: the child runs first and to its end,
// and only then fork() returns in the parent. So nothing ever has to wait

#include <errno.h>
#include <io.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "internal.h"

static pid_t own_pid = 1, parent_pid = 0;

// Children that have ended, until somebody asks for them
#define MAX_ENDED 64
static struct { pid_t pid; int status; } ended[MAX_ENDED];
static unsigned ended_count = 0;

pid_t getpid(void)  { return own_pid; }
pid_t getppid(void) { return parent_pid; }

pid_t fork(void)
{
    register uint64_t x8 asm("x8") = 0x132;
    register int64_t  x0 asm("x0");
    register uint64_t x1 asm("x1");
    asm volatile("svc #0" : "=r"(x0), "=r"(x1) : "r"(x8) : "memory");
    int64_t result = x0;
    uint64_t more = x1;

    if (result < 0) return __set_errno(result);
    if (result == 0) {                      // the child, more is its number
        parent_pid  = own_pid;
        own_pid     = more;
        ended_count = 0;
        return 0;
    }
    if (ended_count == MAX_ENDED)           // nobody has asked for the oldest one
        memmove(ended, ended + 1, --ended_count * sizeof *ended);
    ended[ended_count].pid      = result;
    ended[ended_count++].status = (more & 255) << 8;
    return result;
}

pid_t waitpid(pid_t pid, int *status, int)
{
    for (unsigned i = 0; i < ended_count; i++) {
        if (pid > 0 && ended[i].pid != pid) continue;
        pid = ended[i].pid;
        if (status) *status = ended[i].status;
        ended_count--;
        memmove(ended + i, ended + i + 1, (ended_count - i) * sizeof *ended);
        return pid;
    }
    errno = ECHILD;
    return -1;
}

pid_t wait(int *status)
{
    return waitpid(-1, status, 0);
}

int pipe(int handles[2])
{
    int64_t r = bdos_call(0x133, (uint64_t)handles);
    return r < 0 ? __set_errno(r) : 0;
}

// The BDOS can only redirect the handles 0 to 2
int dup2(int from, int to)
{
    if (to < 0 || to > 2) return __set_errno(ERR_HANDLE);
    int64_t file = from;
    if (from >= 0 && from <= 2) file = bdos_call2(0x46, -1, from);
    if (from == to) return to;
    int64_t r = file < 0 ? ERR_HANDLE : (int64_t)bdos_call2(0x46, file, to);
    return r < 0 ? __set_errno(r) : to;
}

// A program cannot replace itself: the new one runs on top of it, and then it ends
int execve(const char *path, char *const argv[], char *const env[])
{
    size_t size = 1, env_size = 2;
    for (int i = 1; argv[0] && argv[i]; i++) {
        size += strlen(argv[i]) + 3;
        if (strchr(argv[i], '"')) return __set_errno(ERR_INVALID);  // no way to pass it
    }
    for (int i = 0; env && env[i]; i++) env_size += strlen(env[i]) + 1;
    char *line = calloc(size, 1), *block = calloc(env_size, 1);
    if (!line || !block) {
        free(line);
        free(block);
        errno = ENOMEM;
        return -1;
    }
    for (int i = 1; argv[0] && argv[i]; i++) {
        int quotes = !*argv[i] || strpbrk(argv[i], " \t");
        if (i > 1) strcat(line, " ");
        if (quotes) strcat(line, "\"");
        strcat(line, argv[i]);
        if (quotes) strcat(line, "\"");
    }
    char *end = block;
    for (int i = 0; env && env[i]; i++) end = strcpy(end, env[i]) + strlen(env[i]) + 1;

    int64_t error = run_program(path, line, env ? block : 0);
    if (error == 0) _exit(bdos_call(0x4D, 0));
    free(line);
    free(block);
    return __set_errno(error);
}

int execv(const char *path, char *const argv[])
{
    return execve(path, argv, 0);           // 0 = the same environment
}
