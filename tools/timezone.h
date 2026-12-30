// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// timezone.h: from UTC to local time and back

#pragma once
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

// text as in the variable TZ of Unix, for example "CET-1CEST,M3.5.0,M10.5.0/3":
// name, hours to add to get UTC, name in summer, its first and last day (month,
// week, weekday, hour). Week 5 = the last one. 0 = cannot be understood
int timezone_set(const char *text);
// Seconds to add to UTC at the time utc. name = "CET" or "CEST"
long timezone_offset(time_t utc, const char **name);
// Take the variable TZ or the file a:\dos\etc\TZ. program = name for a message if
// it cannot be understood. Without this call it is UTC
void timezone_read(const char *program);
// The clock and the files of a DOS computer have local time
time_t timezone_to_utc(time_t local);
time_t timezone_to_local(time_t utc);

#ifdef __cplusplus
}
#endif
