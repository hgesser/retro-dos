// Retro-DOS, developer manual
// SPDX-License-Identifier: GPL-2.0-or-later
// break.c: reacts to Ctrl-C instead of ending at once

#include <stdio.h>
#include <unistd.h>
#include <keyboard.h>

int main(void)
{
    FILE *f = fopen("numbers.txt", "w");
    if (!f) {
        perror("numbers.txt");
        return 1;
    }
    puts("Ctrl-C ends the program");
    for (int i = 1; !key_break(); i++) {
        fprintf(f, "%d\n", i);
        usleep(100000);
    }
    fprintf(f, "complete\n");           // without key_break() this would never happen
    fclose(f);
    puts("The file is complete");
    return 0;
}
