// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// popen.c: read the output of a command, or write its input. Only one program runs at a
// time, so a file is between them, as with | in COMMAND.COM

#include <errno.h>
#include <io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_PIPES 4

static struct pipe {
    FILE *f;
    char  name[300];
    char *command;                  // "w" only: still has to run
    int   status;
} pipes[MAX_PIPES];

FILE *popen(const char *command, const char *mode)
{
    struct pipe *p = pipes;
    while (p < pipes + MAX_PIPES && p->f) p++;
    if (p == pipes + MAX_PIPES || (mode[0] != 'r' && mode[0] != 'w')) {
        errno = p == pipes + MAX_PIPES ? EMFILE : EINVAL;
        return 0;
    }

    const char *dir = getenv("TEMP");
    if (!dir) dir = "a:\\";
    size_t n = strlen(dir);
    int nr = 0;
    do {
        if (nr == 100 || n > 260) {
            errno = EMFILE;
            return 0;
        }
        snprintf(p->name, sizeof p->name, "%s%spopen%d.$$$", dir,
                 n && strchr("\\/:", dir[n - 1]) ? "" : "\\", nr++);
    } while (access(p->name, 0) == 0);

    size_t size = strlen(command) + strlen(p->name) + 8;
    char *line = malloc(size);
    if (!line) return 0;
    snprintf(line, size, "%s %c \"%s\"", command, mode[0] == 'r' ? '>' : '<', p->name);
    p->command = 0;
    if (mode[0] == 'r') {
        fflush(0);
        p->status = system(line);
        free(line);
    } else {
        p->command = line;
    }
    p->f = fopen(p->name, mode);
    if (!p->f) {
        free(p->command);
        remove(p->name);
    }
    return p->f;
}

int pclose(FILE *f)
{
    struct pipe *p = pipes;
    while (p < pipes + MAX_PIPES && p->f != f) p++;
    if (!f || p == pipes + MAX_PIPES) {
        errno = EINVAL;
        return -1;
    }
    fclose(f);
    if (p->command) {
        fflush(0);
        p->status = system(p->command);
        free(p->command);
    }
    remove(p->name);
    p->f = 0;
    return p->status;
}
