// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// timezone.c: from UTC to local time and back

#include <ctype.h>
#include <libintl.h>
#include <netname.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "timezone.h"

#define NAME_SIZE 16

struct change {                         // from or to summer time
    int  month, week, day;
    long time;                          // seconds since midnight, local time
};

static char name[2][NAME_SIZE] = { "UTC" };     // winter, summer
static long offset[2];
static int  summer;                     // there is summer time
static struct change change[2];         // begin and end

static int read_name(const char **s, char *dst)
{
    int n = 0, quoted = **s == '<';     // <+03> can contain digits, too
    if (quoted) (*s)++;
    while (quoted ? **s && **s != '>' : isalpha((unsigned char)**s)) {
        if (n == NAME_SIZE - 1) return 0;
        dst[n++] = *(*s)++;
    }
    dst[n] = 0;
    if (quoted && *(*s)++ != '>') return 0;
    return n >= 3;
}

static int read_number(const char **s, int max, int *n)
{
    if (!isdigit((unsigned char)**s)) return 0;
    for (*n = 0; isdigit((unsigned char)**s); (*s)++)
        if ((*n = *n * 10 + **s - '0') > max) return 0;
    return 1;
}

// [+-]hours[:minutes[:seconds]]
static int read_time(const char **s, int max_hours, long *seconds)
{
    int sign = 1, h, m = 0, sec = 0;
    if (**s == '+' || **s == '-') sign = *(*s)++ == '-' ? -1 : 1;
    if (!read_number(s, max_hours, &h)) return 0;
    if (**s == ':' && ((*s)++, !read_number(s, 59, &m))) return 0;
    if (**s == ':' && ((*s)++, !read_number(s, 59, &sec))) return 0;
    *seconds = sign * (h * 3600L + m * 60 + sec);
    return 1;
}

static int read_change(const char **s, struct change *c)
{
    if (*(*s)++ != ',' || *(*s)++ != 'M') return 0;
    if (!read_number(s, 12, &c->month) || c->month < 1 || *(*s)++ != '.') return 0;
    if (!read_number(s, 5, &c->week) || c->week < 1 || *(*s)++ != '.') return 0;
    if (!read_number(s, 6, &c->day)) return 0;
    c->time = 2 * 3600;
    if (**s == '/' && ((*s)++, !read_time(s, 167, &c->time))) return 0;
    return 1;
}

static int read_all(const char *s)
{
    summer = 0;
    if (!read_name(&s, name[0]) || !read_time(&s, 24, &offset[0])) return 0;
    offset[0] = -offset[0];
    if (*s == 0) return 1;
    if (!read_name(&s, name[1])) return 0;
    offset[1] = offset[0] + 3600;
    if (*s && *s != ',') {
        if (!read_time(&s, 24, &offset[1])) return 0;
        offset[1] = -offset[1];
    }
    if (!read_change(&s, &change[0])) return 0;
    if (!read_change(&s, &change[1]) || *s) return 0;
    summer = 1;
    return 1;
}

int timezone_set(const char *text)
{
    if (read_all(text)) return 1;
    strcpy(name[0], "UTC");
    offset[0] = summer = 0;
    return 0;
}

// When does the change happen in this year, in UTC?
static time_t change_time(const struct change *c, int year, long offset_before)
{
    struct tm t = { .tm_year = year, .tm_mon = c->month - 1, .tm_mday = 1 };
    time_t first = mktime(&t);          // our mktime does not know time zones
    int day = (c->day - t.tm_wday + 7) % 7 + (c->week - 1) * 7;
    struct tm next = { .tm_year = year, .tm_mon = c->month, .tm_mday = 1 };
    if (first + day * 86400L >= mktime(&next)) day -= 7;
    return first + day * 86400L + c->time - offset_before;
}

long timezone_offset(time_t utc, const char **zone)
{
    int now = 0;
    if (summer) {
        time_t local = utc + offset[0];
        int year = gmtime(&local)->tm_year;
        time_t begin = change_time(&change[0], year, offset[0]);
        time_t end   = change_time(&change[1], year, offset[1]);
        // In the south, summer lasts beyond the end of the year
        now = begin < end ? utc >= begin && utc < end
                          : utc >= begin || utc < end;
    }
    if (zone) *zone = name[now];
    return offset[now];
}

void timezone_read(const char *program)
{
    char line[256], *words[NET_WORDS];
    const char *text = getenv("TZ");
    if (!text || !*text) {
        FILE *f = fopen(NET_CONFIG "TZ", "r");
        text = f && net_config_line(f, line, sizeof line, words) ? words[0] : 0;
        if (f) fclose(f);
    }
    if (text && !timezone_set(text))
        fprintf(stderr, _("%s: time zone \"%s\" is not valid, using UTC\n"), program,
                text);
}

time_t timezone_to_local(time_t utc)
{
    return utc + timezone_offset(utc, 0);
}

// In the hour that exists twice in autumn, this may be the other one
time_t timezone_to_utc(time_t local)
{
    return local - timezone_offset(local - timezone_offset(local, 0), 0);
}
