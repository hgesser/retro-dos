// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// time.h: there is only local time
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

typedef long time_t;                // seconds since 1970-01-01
typedef long clock_t;
#define CLOCKS_PER_SEC 100

struct timespec {
    time_t tv_sec;
    long   tv_nsec;
};
#define TIME_UTC 1

struct tm {
    int tm_sec, tm_min, tm_hour;
    int tm_mday, tm_mon, tm_year;   // month from 0, year from 1900
    int tm_wday, tm_yday, tm_isdst; // day of the week, 0 = Sunday
};

time_t     time(time_t *t);
int        timespec_get(struct timespec *t, int base);  // accurate to 10 ms
clock_t    clock(void);             // hundredths since program start
time_t     mktime(struct tm *t);
struct tm *localtime(const time_t *t);
struct tm *gmtime(const time_t *t);
char      *asctime(const struct tm *t);
char      *ctime(const time_t *t);
// Everything except %E..., %O..., %G, %g and %V. Names in English
size_t     strftime(char *buf, size_t size, const char *format,
                    const struct tm *t);
static inline void tzset(void) {}

int        nanosleep(const struct timespec *t, struct timespec *rest);
double     difftime(time_t end, time_t start);      // in seconds
struct tm *localtime_r(const time_t *t, struct tm *result);
struct tm *gmtime_r(const time_t *t, struct tm *result);

#ifdef __cplusplus
}
#endif
