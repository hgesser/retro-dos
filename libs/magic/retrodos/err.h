// Retro-DOS
// err.h: messages of getopt_long.c, each on a line of its own

#pragma once
#include <stdio.h>

#define warnx(...) (fprintf(stderr, "file: "), fprintf(stderr, __VA_ARGS__), \
                    fputc('\n', stderr))
