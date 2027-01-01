// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// args.c: parameters, environment and exit code

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    const char *home = getenv("HOME");

    printf("I am %s\n", argv[0]);
    for (int i = 1; i < argc; i++) printf("Parameter %d: [%s]\n", i, argv[i]);
    printf("HOME is %s\n", home ? home : "not set");
    return argc > 1 ? 0 : 1;            // for "if errorlevel 1"
}
