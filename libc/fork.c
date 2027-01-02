// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// fork.c: processes as in Unix, with one difference: the child runs first and to its end,
// and only then fork() returns in the parent. So nothing ever has to wait

#include <errno.h>
#include <io.h>
#include <process.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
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
    __check_break(0);                       // Ctrl-C has ended the child, and is for us, too
    raise(SIGCHLD);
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

// The program for a name: "sort" and "a:/dos/sort" also find sort.com, sort.exe or
// sort.bat. 0 = there is none
static int find_program(const char *name, char *full)
{
    static const char types[][5] = { "", ".com", ".exe", ".bat" };
    const char *last = name;
    for (const char *s = name; *s; s++)
        if (*s == '/' || *s == '\\' || *s == ':') last = s + 1;
    if (!*last) return 0;
    for (int i = strchr(last, '.') ? 0 : 1; i < 4; i++) {
        if (strlen(name) + 5 > PATH_SIZE) return 0;
        strcat(strcpy(full, name), types[i]);
        int64_t attr = bdos_call(0x43, (uint64_t)full);
        if (attr >= 0 && !(attr & FILE_DIR)) return 1;
        if (!types[i][0]) return 0;
    }
    return 0;
}

// Append an argument to the line of parameters, in quotation marks if it needs them
static void add_argument(char *line, const char *arg)
{
    const int quotes = !*arg || strpbrk(arg, " \t");
    if (*line) strcat(line, " ");
    if (quotes) strcat(line, "\"");
    strcat(line, arg);
    if (quotes) strcat(line, "\"");
}

// A program cannot replace itself: the new one runs on top of it, and then it ends
int execve(const char *path, char *const argv[], char *const env[])
{
    char full[PATH_SIZE];
    if (!find_program(path, full)) return __set_errno(ERR_NOT_FOUND);
    const int batch = strlen(full) > 4 && stricmp(full + strlen(full) - 4, ".bat") == 0;
    int quotes = 0;
    size_t size = strlen(full) + 8, env_size = 2;
    for (int i = 1; argv[0] && argv[i]; i++) {
        size += 2 * strlen(argv[i]) + 3;
        if (strpbrk(argv[i], "\"\1\2")) quotes = 1;
    }
    if (quotes && batch) return __set_errno(ERR_INVALID);       // no way to pass them
    for (int i = 0; env && env[i]; i++) env_size += strlen(env[i]) + 1;
    char *line = calloc(size, 1), *block = calloc(env_size, 1);
    if (!line || !block) {
        free(line);
        free(block);
        errno = ENOMEM;
        return -1;
    }

    const char *program = full;
    if (batch) {
        program = getenv("COMSPEC");            // only COMMAND.COM can run these
        if (!program) program = "a:\\dos\\command.com";
        add_argument(line, "/c");
        add_argument(line, full);
    }
    for (int i = 1, n = 0; argv[0] && argv[i]; i++) {
        if (!quotes) {
            add_argument(line, argv[i]);
            continue;
        }
        line[n++] = ARGUMENT;
        for (const char *s = argv[i]; *s; s++) {
            if (*s == ARGUMENT || *s == ESCAPE) line[n++] = ESCAPE, line[n++] = '0' + *s;
            else                                line[n++] = *s;
        }
        line[n] = 0;
    }
    char *end = block;
    for (int i = 0; env && env[i]; i++) end = strcpy(end, env[i]) + strlen(env[i]) + 1;

    int64_t error = run_program(program, line, env ? block : 0);
    if (error == 0) _exit(bdos_call(0x4D, 0));
    free(line);
    free(block);
    return __set_errno(error);
}

int execv(const char *path, char *const argv[])
{
    return execve(path, argv, 0);           // 0 = the same environment
}

int execvp(const char *name, char *const argv[])
{
    char dir[PATH_SIZE], full[PATH_SIZE];
    if (strpbrk(name, "/\\:") || find_program(name, full)) return execv(name, argv);
    const char *s = getenv("PATH");
    while (s && *s) {
        size_t n = strcspn(s, ";");
        if (n > 0 && n + strlen(name) + 2 < sizeof dir) {
            memcpy(dir, s, n);
            if (!strchr("/\\:", dir[n - 1])) dir[n++] = '\\';
            strcpy(dir + n, name);
            if (find_program(dir, full)) return execv(full, argv);
        }
        s += strcspn(s, ";");
        if (*s) s++;
    }
    return __set_errno(ERR_NOT_FOUND);
}

// The parameters of execl() and execlp() as an array. What does not fit is an error
#define MAX_ARGS 64
static int collect(char **argv, const char *arg0, va_list args)
{
    int n = 0;
    for (const char *s = arg0; s; s = va_arg(args, const char *)) {
        if (n == MAX_ARGS) {
            errno = E2BIG;
            return 0;
        }
        argv[n++] = (char *)s;
    }
    argv[n] = 0;
    return 1;
}

int execl(const char *path, const char *arg0, ...)
{
    char *argv[MAX_ARGS + 1];
    va_list args;
    va_start(args, arg0);
    const int ok = collect(argv, arg0, args);
    va_end(args);
    return ok ? execv(path, argv) : -1;
}

int execlp(const char *name, const char *arg0, ...)
{
    char *argv[MAX_ARGS + 1];
    va_list args;
    va_start(args, arg0);
    const int ok = collect(argv, arg0, args);
    va_end(args);
    return ok ? execvp(name, argv) : -1;
}
