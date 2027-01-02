/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   sys/times.h: the system does not count how long a program calculates, only how long it
   has been running */
#pragma once
#include <time.h>
struct tms { clock_t tms_utime, tms_stime, tms_cutime, tms_cstime; };
clock_t times(struct tms *t);
#define CLK_TCK 100
