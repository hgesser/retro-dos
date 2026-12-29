// Retro-DOS, C-Bibliothek
// start.c: Anfang und Ende eines Programms mit main(argc, argv).
// Programme mit eigenem dos_main() bekommen diese Datei nicht

#include <errno.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>
#include "internal.h"

#define MAX_ARGS   64
#define MAX_EXIT   32
#define STACK_SIZE 0x20000          // 128 KB, der Rest gehört malloc

int main(int argc, char **argv);

extern char __bss_end[];            // hier hört das Programm auf

static const char *environment;
static void (*exit_functions[MAX_EXIT])(void);
static int exit_count = 0;

// Zeile in Wörter zerlegen, "..." hält Leerzeichen zusammen.
// Platzhalter wie *.txt löst jedes Programm selbst auf, wie unter DOS
static int split(char *s, char **argv)
{
    int argc = 1;                   // argv[0] ist der Programmpfad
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

// Der Pfad des Programms steht hinter der Umgebung, siehe bdos.h
static char *program_path(const char *env)
{
    while (*env) env += strlen(env) + 1;
    return (char *)env + 3;
}

int    __argc;
char **__argv;                      // kennen viele DOS-Programme

uint64_t dos_main(const char *args, const char *env)
{
    static char *argv[MAX_ARGS + 1];
    static char line[512];

    // Über dem Stack liegt die Umgebung, unter ihm der freie Speicher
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

// Ändert die Umgebung an ihrem Platz. Auch Programme, die dieses hier
// startet, bekommen dann den neuen Wert. Ein leerer löscht die Variable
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
    const char *path = s + 3;           // dahinter 1, 0 und der Programmpfad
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
