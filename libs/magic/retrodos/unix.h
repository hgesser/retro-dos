// Retro-DOS
// unix.h: was libmagic von Unix erwartet, siehe unix.c. Der Compiler liest
// diese Datei vor jeder von libmagic, das steht im Makefile
#pragma once
#include <limits.h>
#include <sys/types.h>
#include <unistd.h>
#undef MAXEXT                   // so heißt in libmagic etwas anderes

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define R_OK 4
#define W_OK 2
#define X_OK 1
#define PIPE_BUF 4096

extern char *optarg;            // aus getopt_long.c
extern int   optind;

pid_t  fork(void);
pid_t  vfork(void);
int    pipe(int *handles);
int    dup2(int from, int to);
int    execvp(const char *program, char *const *args);
int    mkstemp(char *name);
mode_t umask(mode_t mask);
