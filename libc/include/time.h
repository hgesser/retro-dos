// Retro-DOS, C-Bibliothek. Es gibt nur die Ortszeit
#pragma once
#include <stddef.h>

typedef long time_t;                // Sekunden seit dem 01.01.1970
typedef long clock_t;
#define CLOCKS_PER_SEC 100

struct timespec {
    time_t tv_sec;
    long   tv_nsec;
};
#define TIME_UTC 1

struct tm {
    int tm_sec, tm_min, tm_hour;
    int tm_mday, tm_mon, tm_year;   // Monat ab 0, Jahr ab 1900
    int tm_wday, tm_yday, tm_isdst; // Wochentag, 0 = Sonntag
};

time_t     time(time_t *t);
int        timespec_get(struct timespec *t, int base);  // auf 10 ms genau
clock_t    clock(void);             // Hundertstel seit Programmstart
time_t     mktime(struct tm *t);
struct tm *localtime(const time_t *t);
struct tm *gmtime(const time_t *t);
char      *asctime(const struct tm *t);
char      *ctime(const time_t *t);
// Alles außer %E..., %O..., %G, %g und %V. Namen auf Englisch
size_t     strftime(char *buf, size_t size, const char *format,
                    const struct tm *t);
static inline void tzset(void) {}
