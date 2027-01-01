// hello.c: the first program. It uses only standard C, so it also runs on other systems
// tcc hello.c

#include <stdio.h>

int main(int argc, char **argv)
{
    printf("Hello from %s\n", argv[0]);
    for (int i = 1; i < argc; i++)
        printf("Parameter %d: %s\n", i, argv[i]);
    return 0;
}
