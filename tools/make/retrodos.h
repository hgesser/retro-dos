// Retro-DOS. Like pdpmake this file is in the public domain
// retrodos.h: what pdpmake needs from the system, see retrodos.c

#pragma once
#include <time.h>

// Exit codes are simply numbers here, there are no signals
#define WIFEXITED(status)   ((status) >= 0)
#define WEXITSTATUS(status) (status)
#define WIFSIGNALED(status) 0
#define WTERMSIG(status)    0

#define CLOCK_REALTIME 0
#define clock_gettime(clock, t) timespec_get(t, TIME_UTC)

// Format of libraries
#define ARMAG  "!<arch>\n"
#define SARMAG 8
#define ARFMAG "`\n"
struct ar_hdr {
    char ar_name[16], ar_date[12], ar_uid[6], ar_gid[6], ar_mode[8], ar_size[10], ar_fmag[2];
};

void  retrodos_start(void);                         // fills environ
int   retrodos_system(const char *command);         // returns the exit code, -1 = error
int   retrodos_touch(const char *name);
void  retrodos_check_clock(const char *name, time_t time);
char *last_separator(const char *path);             // the last / or \, or 0
