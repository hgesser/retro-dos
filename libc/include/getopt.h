// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// getopt.h: options on the command line

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
extern char *optarg;                // the value of the option
extern int   optind;                // the first word that is no option
extern int   opterr;                // 0 = no messages about errors
extern int   optopt;                // the option with the error

int getopt(int argc, char *const *argv, const char *options);

#define no_argument       0
#define required_argument 1
#define optional_argument 2
struct option {
    const char *name;
    int         has_arg;
    int        *flag;
    int         val;
};
int getopt_long(int argc, char *const *argv, const char *options,
                const struct option *longer, int *index);

#ifdef __cplusplus
}
#endif
