// Retro-DOS, C library
// start.c: start and end of a program with main(argc, argv). Programs with a
// dos_main() of their own do not get this file

#include <errno.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

#define MAX_ARGS   64
#define MAX_EXIT   32
#define STACK_SIZE 0x20000          // 128 KB, the rest belongs to malloc

int main(int argc, char **argv);

extern char __bss_end[];            // the program ends here

static const char *environment;
static void (*exit_functions[MAX_EXIT])(void);
static int exit_count = 0;

// Split the line into words, "..." keeps spaces together. Every program expands
// wildcards such as *.txt itself, as in DOS
static int split(char *s, char **argv)
{
    int argc = 1;                   // argv[0] is the program path
    while (argc < MAX_ARGS) {
        while (*s == ' ' || *s == '\t') s++;
        if (*s == 0) break;
        char *dst = s;
        int quoted = 0;
        argv[argc++] = dst;
        while (*s && (quoted || (*s != ' ' && *s != '\t'))) {
            if (*s == '"') quoted = !quoted;
            else           *dst++ = *s;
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
    static char *argv[MAX_ARGS + 1];
    static char line[512];

    // The environment is above the stack, the free memory below it
    environment = env;
    __heap_init(__bss_end, (char *)env - STACK_SIZE);
    __clock_init();
    strncpy(line, args ? args : "", sizeof line - 1);
    argv[0] = program_path(env);
    __argv = argv;
    __argc = split(line, argv);
    exit(main(__argc, __argv));
}

char *getenv(const char *name)
{
    size_t n = strlen(name);
    for (const char *s = environment; s && *s; s += strlen(s) + 1)
        if (strnicmp(s, name, n) == 0 && s[n] == '=')
            return (char *)&s[n + 1];
    return 0;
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
    const char *s = environment;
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
    memcpy((char *)environment, copy, used + strlen(path) + 1);
    __argv[0] = (char *)environment + used;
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
