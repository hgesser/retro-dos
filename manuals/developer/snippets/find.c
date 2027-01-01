// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// find.c: wildcards, date and time with the functions of the BDOS

#include <stdio.h>
#include <bdos.h>

int main(int argc, char **argv)
{
    struct find_data f;
    const char *pattern = argc > 1 ? argv[1] : "*.*";
    int error = bdos_call2(0x4E, (uint64_t)pattern, (uint64_t)&f);

    while (error == 0) {
        printf("%04d-%02d-%02d %02d:%02d %10u  %s%s\n",
               1980 + (f.date >> 9), f.date >> 5 & 15, f.date & 31,
               f.time >> 11, f.time >> 5 & 63, f.size, f.name,
               f.attr & FILE_DIR ? "\\" : "");
        error = bdos_call(0x4F, (uint64_t)&f);
    }
    if (error != ERR_NOT_FOUND) printf("Error %d\n", error);
    return error != ERR_NOT_FOUND;
}
