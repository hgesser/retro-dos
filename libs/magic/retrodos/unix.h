// Retro-DOS
// unix.h: what libmagic expects from Unix, see unix.c. The compiler reads this
// file before every file of libmagic, the Makefile takes care of that
#pragma once
#include <limits.h>
#include <sys/types.h>
#include <unistd.h>
#undef MAXEXT                   // libmagic uses this name for something else

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define R_OK 4
#define W_OK 2
#define X_OK 1
#define PIPE_BUF 4096

extern char *optarg;            // from getopt_long.c
extern int   optind;

pid_t  fork(void);
pid_t  vfork(void);
int    pipe(int *handles);
int    dup2(int from, int to);
int    execvp(const char *program, char *const *args);
int    mkstemp(char *name);
mode_t umask(mode_t mask);
