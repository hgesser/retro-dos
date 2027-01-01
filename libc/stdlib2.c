// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// stdlib2.c: more for stdlib.h and time.h, rarely needed

#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

long long atoll(const char *s) { return strtol(s, 0, 10); }
long long llabs(long long n)   { return n < 0 ? -n : n; }

lldiv_t lldiv(long long a, long long b)
{
    return (lldiv_t){ a / b, a % b };
}

static uint64_t state = 1;

void srandom(unsigned seed) { state = seed; }

long random(void)                       // 0 to 2^31 - 1
{
    state = state * 6364136223846793005UL + 1442695040888963407UL;
    return state >> 33;
}

int putenv(char *text)                  // makes a copy, unlike in Unix
{
    char *value = strchr(text, '=');
    if (!value) {
        errno = EINVAL;
        return -1;
    }
    char *name = strndup(text, value - text);
    if (!name) return -1;
    int result = setenv(name, value + 1, 1);
    free(name);
    return result;
}

int unsetenv(const char *name) { return setenv(name, "", 1); }

double difftime(time_t end, time_t start) { return end - start; }

struct tm *localtime_r(const time_t *t, struct tm *result)
{
    *result = *localtime(t);
    return result;
}

struct tm *gmtime_r(const time_t *t, struct tm *result)
{
    return localtime_r(t, result);
}
