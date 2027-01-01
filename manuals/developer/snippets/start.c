// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// start.c: three ways to run other programs

#include <process.h>
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    // A line for COMMAND.COM, also with > and |
    system("dir a:\\ > files.txt");

    // A program directly, with its full path. Returns its exit code
    int code = spawnl(P_WAIT, "a:\\dos\\sort.com", "sort", "files.txt", NULL);
    printf("sort returned %d\n", code);

    // The output of a command as a file
    char line[200];
    FILE *f = popen("ver", "r");
    if (f && fgets(line, sizeof line, f)) printf("This is %s", line);
    if (f) pclose(f);
    remove("files.txt");
    return 0;
}
