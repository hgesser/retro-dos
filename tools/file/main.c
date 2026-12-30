// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// main.c: in Unix the shell expands wildcards such as *.txt, here we do it
// before the actual program (file.c) starts. We also tell it where the rules
// are: next to file.com

#include <dir.h>
#include <libintl.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int file_main(int argc, char **argv);

static char **list = 0;
static int    count = 0, room = 0;

static void add(const char *s)
{
    if (count + 1 >= room) {
        room = room ? room * 2 : 64;
        list = realloc(list, room * sizeof *list);
    }
    char *copy = list ? strdup(s) : 0;
    if (!copy) {
        fprintf(stderr, _("file: not enough memory\n"));
        exit(1);
    }
    list[count++] = copy;
    list[count]   = 0;
}

static void add_matches(const char *pattern)
{
    char drive[MAXDRIVE], dir[MAXDIR], path[MAXPATH + 256];
    struct ffblk f;
    int before = count;

    fnsplit(pattern, drive, dir, 0, 0);
    for (int r = findfirst(pattern, &f, FA_DIREC); r == 0; r = findnext(&f)) {
        if (strcmp(f.ff_name, ".") == 0 || strcmp(f.ff_name, "..") == 0)
            continue;
        snprintf(path, sizeof path, "%s%s%s", drive, dir, f.ff_name);
        add(path);
    }
    if (count == before) add(pattern);      // file reports the error
}

int main(int argc, char **argv)
{
    if (!getenv("MAGIC")) {
        char drive[MAXDRIVE], dir[MAXDIR], path[MAXPATH + 16];
        fnsplit(argv[0], drive, dir, 0, 0);
        snprintf(path, sizeof path, "%s%smagic.mgc", drive, dir);
        setenv("MAGIC", path, 1);
    }

    add("file");
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-' && strpbrk(argv[i], "*?")) add_matches(argv[i]);
        else                                             add(argv[i]);
    }
    return file_main(count, list);
}
