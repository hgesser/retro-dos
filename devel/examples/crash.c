// crash.c: typical errors, and what the system tells about them
// crash 1 = null pointer, crash 2 = endless recursion, crash 3 = assert

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

struct person {
    const char    *name;
    struct person *boss;
};

static const char *boss_of(const struct person *p)
{
    return p->boss->name;           // and who is the boss of the boss?
}

static long factorial(long n)
{
    return n * factorial(n - 1);    // the end is missing
}

static double average(int sum, int count)
{
    assert(count > 0);              // stops here if it is not true
    return (double)sum / count;
}

int main(int argc, char **argv)
{
    struct person anna = { "Anna", 0 }, ben = { "Ben", &anna };

    switch (argc > 1 ? atoi(argv[1]) : 0) {
        case 1:
            printf("The boss of %s is %s\n", ben.name, boss_of(&ben));
            printf("The boss of %s is %s\n", anna.name, boss_of(&anna));
            break;
        case 2:
            printf("%ld\n", factorial(5));
            break;
        case 3:
            printf("%g\n", average(0, 0));
            break;
        default:
            puts("Usage: crash 1, 2 or 3");
    }
    return 0;
}
