// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// copyfile.c: copies a file and checks every step

#include <stdio.h>

int main(int argc, char **argv)
{
    static char buf[65536];
    size_t n;

    if (argc != 3) {
        puts("Usage: copyfile from to");
        return 1;
    }
    FILE *in = fopen(argv[1], "rb");
    if (!in) {
        perror(argv[1]);
        return 1;
    }
    FILE *out = fopen(argv[2], "wb");
    if (!out) {
        perror(argv[2]);
        return 1;
    }
    while ((n = fread(buf, 1, sizeof buf, in)) > 0)
        if (fwrite(buf, 1, n, out) != n) break;
    int failed = ferror(in) | ferror(out);
    fclose(in);
    if (fclose(out) != 0 || failed) {   // the last bytes are only written here
        perror("copyfile");
        remove(argv[2]);
        return 1;
    }
    return 0;
}
