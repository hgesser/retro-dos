// twocores.c: lets the second core calculate, while the first one talks to the user
// tcc twocores.c

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <bdos.h>

// This part runs on the second core. It has no screen: what it prints goes to dmesg
static int count_primes(int limit)
{
    int count = 0;
    for (int n = 2; n < limit; n++) {
        int prime = 1;
        for (int i = 2; i * i <= n && prime; i++)
            if (n % i == 0) prime = 0;
        count += prime;
        if (n % 1000 == 0) bdos_call(0x0B, 0);      // gives function 125h a chance
    }
    printf("found %d prime numbers\n", count);
    return count;
}

int main(int argc, char **argv)
{
    if (argc > 1) return count_primes(atoi(argv[1]));

    // Start this program a second time, with a parameter
    int error = bdos_call3(0x123, (uint64_t)argv[0], (uint64_t)"2000000", 0);
    if (error) {
        printf("The second core is busy or missing, error %d\n", error);
        return 1;
    }
    struct core_info info;
    printf("Calculating ");
    while (bdos_call2(0x124, 1, (uint64_t)&info) == 0 && info.running) {
        printf(".");
        fflush(stdout);
        usleep(200000);
    }
    printf("\nThere are %ld prime numbers below 2000000\n", (long)info.code);
    return 0;
}
