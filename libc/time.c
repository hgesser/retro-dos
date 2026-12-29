// Retro-DOS, C-Bibliothek
// time.c: Datum und Uhrzeit

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "internal.h"

// Tage vom 01.01.1970 bis zum Datum. Das Jahr beginnt hier im März,
// dann liegt der Schalttag am Ende
static long days_from_date(long y, int m, int d)
{
    if (m <= 2) y--;
    long era = (y >= 0 ? y : y - 399) / 400;
    long year = y - era * 400;
    long day = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    return era * 146097 + year * 365 + year / 4 - year / 100 + day - 719468;
}

static long clock_now(void)             // Hundertstel seit 1970
{
    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    return ((days_from_date(t.year, t.month, t.day) * 24 + t.hour) * 3600
            + t.minute * 60 + t.second) * 100 + t.hundredth;
}

static long clock_start;

void __clock_init(void)
{
    clock_start = clock_now();
}

clock_t clock(void)
{
    return clock_now() - clock_start;
}

time_t time(time_t *t)
{
    time_t now = clock_now() / 100;
    if (t) *t = now;
    return now;
}

int timespec_get(struct timespec *t, int base)
{
    if (base != TIME_UTC) return 0;
    long now = clock_now();
    t->tv_sec  = now / 100;
    t->tv_nsec = now % 100 * 10000000;
    return base;
}

struct tm *localtime(const time_t *t)
{
    static struct tm r;
    long days = *t / 86400, rest = *t % 86400;
    if (rest < 0) {
        rest += 86400;
        days--;
    }
    r.tm_hour = rest / 3600;
    r.tm_min  = rest / 60 % 60;
    r.tm_sec  = rest % 60;
    r.tm_wday = ((days + 4) % 7 + 7) % 7;       // 01.01.1970: Donnerstag

    long year = 1970 + days / 366;              // höchstens zu klein
    if (days < 0) year = 1970 + days / 365 - 1;
    while (days_from_date(year + 1, 1, 1) <= days) year++;
    int month = 1;
    while (month < 12 && days_from_date(year, month + 1, 1) <= days) month++;
    r.tm_year  = year - 1900;
    r.tm_mon   = month - 1;
    r.tm_mday  = days - days_from_date(year, month, 1) + 1;
    r.tm_yday  = days - days_from_date(year, 1, 1);
    r.tm_isdst = 0;
    return &r;
}

struct tm *gmtime(const time_t *t)
{
    return localtime(t);
}

time_t mktime(struct tm *t)
{
    long months = t->tm_year * 12L + t->tm_mon;     // auch Monat 13 geht
    long year = months / 12, month = months % 12;
    if (month < 0) {
        month += 12;
        year--;
    }
    time_t r = ((days_from_date(year + 1900, month + 1, 1) + t->tm_mday - 1)
                * 24 + t->tm_hour) * 3600 + t->tm_min * 60L + t->tm_sec;
    *t = *localtime(&r);
    return r;
}

char *asctime(const struct tm *t)
{
    static char buf[64];
    snprintf(buf, sizeof buf, "%.3s %.3s %2d %02d:%02d:%02d %d\n",
             &"SunMonTueWedThuFriSat"[t->tm_wday * 3],
             &"JanFebMarAprMayJunJulAugSepOctNovDec"[t->tm_mon * 3],
             t->tm_mday, t->tm_hour, t->tm_min, t->tm_sec,
             1900 + t->tm_year);
    return buf;
}

char *ctime(const time_t *t)
{
    return asctime(localtime(t));
}

size_t strftime(char *buf, size_t size, const char *format, const struct tm *t)
{
    static const char days[][10] = { "Sunday", "Monday", "Tuesday",
        "Wednesday", "Thursday", "Friday", "Saturday" };
    static const char months[][10] = { "January", "February", "March",
        "April", "May", "June", "July", "August", "September", "October",
        "November", "December" };
    const char *day   = t->tm_wday >= 0 && t->tm_wday < 7 ? days[t->tm_wday] : "?";
    const char *month = t->tm_mon >= 0 && t->tm_mon < 12 ? months[t->tm_mon] : "?";
    int year = t->tm_year + 1900, hour12 = (t->tm_hour + 11) % 12 + 1;
    size_t used = 0;

    for (; *format; format++) {
        char part[128];
        const char *all = 0;            // steht für mehrere andere
        if (*format != '%') {
            part[0] = *format;
            part[1] = 0;
        } else switch (*++format) {
            #define PART(...) snprintf(part, sizeof part, __VA_ARGS__); break
            case 'a': PART("%.3s", day);
            case 'A': PART("%s", day);
            case 'b':
            case 'h': PART("%.3s", month);
            case 'B': PART("%s", month);
            case 'C': PART("%02d", year / 100);
            case 'd': PART("%02d", t->tm_mday);
            case 'e': PART("%2d", t->tm_mday);
            case 'H': PART("%02d", t->tm_hour);
            case 'I': PART("%02d", hour12);
            case 'j': PART("%03d", t->tm_yday + 1);
            case 'm': PART("%02d", t->tm_mon + 1);
            case 'M': PART("%02d", t->tm_min);
            case 'n': PART("\n");
            case 'p': PART("%s", t->tm_hour < 12 ? "AM" : "PM");
            case 'S': PART("%02d", t->tm_sec);
            case 't': PART("\t");
            case 'u': PART("%d", (t->tm_wday + 6) % 7 + 1);
            case 'U': PART("%02d", (t->tm_yday + 7 - t->tm_wday) / 7);
            case 'w': PART("%d", t->tm_wday);
            case 'W': PART("%02d", (t->tm_yday + 7 - (t->tm_wday + 6) % 7) / 7);
            case 'y': PART("%02d", year % 100);
            case 'Y': PART("%d", year);
            case 'z': PART("+0000");
            case 'Z': PART("%s", "");   // eine Zeitzone kennen wir nicht
            case '%': PART("%%");
            case 'c': all = "%a %b %e %H:%M:%S %Y"; break;
            case 'D':
            case 'x': all = "%m/%d/%y";    break;
            case 'F': all = "%Y-%m-%d";    break;
            case 'r': all = "%I:%M:%S %p"; break;
            case 'R': all = "%H:%M";       break;
            case 'T':
            case 'X': all = "%H:%M:%S";    break;
            default:  return 0;
        }
        if (all) strftime(part, sizeof part, all, t);
        size_t n = strlen(part);
        if (used + n >= size) return 0;     // passt nicht
        memcpy(buf + used, part, n);
        used += n;
    }
    if (used < size) buf[used] = 0;
    return used;
}
