// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// getopt.c: options on the command line. They end at the first other word

#include <getopt.h>
#include <stdio.h>
#include <string.h>

char *optarg;
int   optind = 1, opterr = 1, optopt;

static int position = 0;            // in a word with several options such as -abc

static int fail(char *const *argv, const char *options, const char *what, const char *name,
                int length)
{
    if (opterr && *options != ':')
        fprintf(stderr, "%s: %s -- %.*s\n", argv[0], what, length, name);
    return '?';
}

static int long_option(int argc, char *const *argv, const char *options,
                       const struct option *longer, int *index)
{
    const char *word = argv[optind++] + 2;
    size_t n = strcspn(word, "=");
    int found = -1, count = 0;
    for (int i = 0; longer[i].name; i++) {
        if (strncmp(longer[i].name, word, n) != 0) continue;
        found = i;
        count++;
        if (longer[i].name[n] == 0) {       // not just the beginning
            count = 1;
            break;
        }
    }
    optopt = 0;
    if (count != 1)
        return fail(argv, options, count ? "ambiguous option" : "unknown option", word, n);
    const struct option *o = &longer[found];
    optopt = o->val;
    if (word[n] == '=') {
        if (o->has_arg == no_argument)
            return fail(argv, options, "option takes no value", word, n);
        optarg = (char *)word + n + 1;
    } else if (o->has_arg == required_argument) {
        if (optind >= argc) {
            fail(argv, options, "option needs a value", word, n);
            return *options == ':' ? ':' : '?';
        }
        optarg = argv[optind++];
    }
    if (index) *index = found;
    if (!o->flag) return o->val;
    *o->flag = o->val;
    return 0;
}

int getopt_long(int argc, char *const *argv, const char *options,
                const struct option *longer, int *index)
{
    optarg = 0;
    if (optind == 0) {                      // start again
        optind = 1;
        position = 0;
    }
    if (position == 0) {
        if (optind >= argc || argv[optind][0] != '-' || argv[optind][1] == 0) return -1;
        if (strcmp(argv[optind], "--") == 0) {
            optind++;
            return -1;
        }
        if (longer && argv[optind][1] == '-')
            return long_option(argc, argv, options, longer, index);
        position = 1;
    }

    const char *word = argv[optind];
    int c = word[position++];
    const char *known = c == ':' ? 0 : strchr(options, c);
    int last = word[position] == 0;
    optopt = c;
    if (known && known[1] == ':') {
        if (!last)                                optarg = (char *)word + position;
        else if (known[2] != ':' && optind + 1 < argc) optarg = argv[++optind];
        last = 1;
        if (!optarg && known[2] != ':') {
            optind++;
            position = 0;
            fail(argv, options, "option needs a value", &word[strlen(word) - 1], 1);
            return *options == ':' ? ':' : '?';
        }
    }
    const char *name = &word[position - 1];
    if (last) {
        optind++;
        position = 0;
    }
    return known ? c : fail(argv, options, "unknown option", name, 1);
}

int getopt(int argc, char *const *argv, const char *options)
{
    return getopt_long(argc, argv, options, 0, 0);
}
