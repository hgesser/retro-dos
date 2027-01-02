// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// start.c: start and end of a program with main(argc, argv). Programs with a
// dos_main() of their own do not get this file

#include <errno.h>
#include <nls.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

#define MAX_EXIT   32
#define WALL       0x4000
#define LEAST_HEAP 0x4000           // malloc gets more from the BDOS when it needs it

int main(int argc, char **argv);

extern char __bss_end[];            // the program ends here
extern void (*__init_start[])(void), (*__init_end[])(void);     // C++, program.ld

// Size of the stack, the rest belongs to malloc. As with Borland a program can define
// another value: unsigned _stklen = 0x100000;
__attribute__((weak)) unsigned _stklen = 0x20000;

static void (*exit_functions[MAX_EXIT])(void);
static int exit_count = 0;

// Split the line into words, "..." keeps spaces together. Every program expands
// wildcards such as *.txt itself, as in DOS
//
// A program for Unix may want to do that only without quotation marks, and can have this
// function, which is called with the number of every argument that stays as it is
__attribute__((weak)) void __quoted_argument(int n);

static int split(char *s, char **argv, int most)
{
    int argc = 1;                   // argv[0] is the program path
    if (*s == ARGUMENT) {           // from execve(), see internal.h
        while (*s && argc < most) {
            *s++ = 0;
            if (__quoted_argument) __quoted_argument(argc);
            argv[argc++] = s;
            char *dst = s;
            while (*s && *s != ARGUMENT) {
                if (*s == ESCAPE && s[1]) s++, *dst++ = *s++ - '0';
                else                      *dst++ = *s++;
            }
            if (dst < s) *dst = 0;
        }
        argv[argc] = 0;
        return argc;
    }
    while (argc < most) {
        while (*s == ' ' || *s == '\t') s++;
        if (*s == 0) break;
        char *dst = s;
        int quoted = 0;
        argv[argc++] = dst;
        while (*s && (quoted || (*s != ' ' && *s != '\t'))) {
            if (*s != '"') *dst++ = *s;
            else {
                quoted = !quoted;
                if (__quoted_argument) __quoted_argument(argc - 1);
            }
            s++;
        }
        if (*s) s++;
        *dst = 0;
    }
    argv[argc] = 0;
    return argc;
}

// The path of the program follows the environment, see bdos.h
static char *program_path(const char *env)
{
    while (*env) env += strlen(env) + 1;
    return (char *)env + 3;
}

int    __argc;
char **__argv;                      // known to many DOS programs

uint64_t dos_main(const char *args, const char *env)
{
    // The environment is above the stack, the free memory below it. Between them is a small
    // area without access, so that a full stack is noticed and destroys nothing
    char *end = (char *)env - _stklen;
    // A large program leaves less room for the stack than it may want
    if (end < __bss_end + LEAST_HEAP) end = __bss_end + LEAST_HEAP;
    char *wall = (char *)((uint64_t)end & -4096) - WALL;
    if (wall > __bss_end && bdos_call2(0x131, (uint64_t)wall, WALL) == 0) end = wall;
    __heap_init(__bss_end, end);
    __clock_init();
    size_t length = args ? strlen(args) : 0, most = length / 2 + 2;
    char  *line = malloc(length + 1);
    char **argv = malloc((most + 1) * sizeof *argv);
    if (!line || !argv) _exit(ENOMEM);
    memcpy(line, args ? args : "", length + 1);
    argv[0] = program_path(env);
    __argv = argv;
    __argc = split(line, argv, most);
    for (void (**f)(void) = __init_start; f < __init_end; f++) (*f)();
    exit(main(__argc, __argv));
}

// Changes the environment in place. Programs started by this one then get the
// new value, too. An empty one deletes the variable
int setenv(const char *name, const char *value, int overwrite)
{
    static char copy[ENV_SIZE];
    size_t n = strlen(name), used = 0;
    if (n == 0 || strchr(name, '=')) {
        errno = EINVAL;
        return -1;
    }
    if (getenv(name) && !overwrite) return 0;
    const char *s = __environment;
    for (; *s; s += strlen(s) + 1) {
        if (strnicmp(s, name, n) == 0 && s[n] == '=') continue;
        strcpy(copy + used, s);
        used += strlen(s) + 1;
    }
    const char *path = s + 3;           // followed by 1, 0 and the program path
    if (used + n + strlen(value) + strlen(path) + 7 > ENV_SIZE) {
        errno = ENOMEM;
        return -1;
    }
    if (*value) {
        strcpy(copy + used, name);
        strupr(copy + used);
        strcat(copy + used, "=");
        strcat(copy + used, value);
        used += strlen(copy + used) + 1;
    }
    copy[used++] = 0;
    copy[used++] = 1;
    copy[used++] = 0;
    strcpy(copy + used, path);
    memcpy((char *)__environment, copy, used + strlen(path) + 1);
    __argv[0] = (char *)__environment + used;
    return 0;
}

int system(const char *command)
{
    const char *shell = getenv("COMSPEC");
    if (!shell) shell = "A:\\DOS\\COMMAND.COM";
    if (!command) return 1;
    return *command ? spawnl(P_WAIT, shell, shell, "/c", command, NULL)
                    : spawnl(P_WAIT, shell, shell, NULL);
}

int atexit(void (*function)(void))
{
    if (exit_count == MAX_EXIT) return -1;
    exit_functions[exit_count++] = function;
    return 0;
}

void _exit(int code)
{
    bdos_call(0x4C, (uint64_t)code);
    for (;;)
        ;
}

void exit(int code)
{
    while (exit_count > 0)
        exit_functions[--exit_count]();
    __stdio_close();
    _exit(code);
}
