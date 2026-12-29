// Retro-DOS: für libmagic, siehe unix.c
#pragma once
#include <sys/types.h>

#define WIFEXITED(status)   0
#define WEXITSTATUS(status) 0
pid_t waitpid(pid_t pid, int *status, int options);
