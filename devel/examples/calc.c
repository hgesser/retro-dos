// calc.c: a program from two files. This one talks to the user, parser.c calculates
// Retro-DOS: tcc calc.c parser.c        macOS or Linux: cc calc.c parser.c -o calc -lm

#include <stdio.h>
#include <string.h>
#include "parser.h"

static int show(const char *text)
{
    double result;
    int error = calculate(text, &result);
    if (error) printf("Error at character %d\n", error);
    else       printf("%.10g\n", result);
    return error != 0;
}

int main(int argc, char **argv)
{
    char line[200];
    if (argc > 1) return show(argv[1]);         // calc "2 * (3 + 4)"

    puts("Example: 2 * (3 + sqrt 16) ^ 2    An empty line ends the program");
    for (;;) {
        printf("> ");
        fflush(stdout);
        if (!fgets(line, sizeof line, stdin)) break;
        line[strcspn(line, "\n")] = 0;
        if (line[0] == 0) break;
        show(line);
    }
    return 0;
}
