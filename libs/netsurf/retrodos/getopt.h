// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// getopt.h: options on the command line

#pragma once

struct option {
    const char *name;
    int         has_arg;
    int        *flag;
    int         val;
};

extern char *optarg;
extern int   optind;

// Only knows options with one letter
int getopt_long(int argc, char **argv, const char *letters, const struct option *options,
                int *index);
