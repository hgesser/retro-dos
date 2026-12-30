// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// clock.c: date and time
//
// The Pi 4 has no clock that keeps running without power, and we do not use the
// one of the Pi 5 yet. We remember the time at boot and keep counting with the
// counter of the ARM core.

#include "clock.h"

// we count in hundredths of a second since 1980-01-01
#define PER_SECOND 100
#define PER_DAY    (86400 * PER_SECOND)

static uint64_t start_time;         // time when it was set
static uint64_t start_counter;      // counter value at that moment

static uint64_t counter(void)
{
    uint64_t v;
    asm volatile("isb \n mrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static uint64_t counter_frequency(void)     // steps per second
{
    uint64_t v;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static unsigned days_in_year(unsigned year)     // 1980 to 2099
{
    return year % 4 == 0 ? 366 : 365;
}

static unsigned days_in_month(unsigned month, unsigned year)
{
    static const uint8_t days[12] = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
    };
    return month == 2 && year % 4 == 0 ? 29 : days[month - 1];
}

static uint64_t now(void)
{
    return start_time
           + (counter() - start_counter) * PER_SECOND / counter_frequency();
}

static void set(uint64_t time)
{
    start_time    = time;
    start_counter = counter();
}

void clock_get(struct date_time *t)
{
    uint64_t time = now();
    unsigned days = time / PER_DAY;
    unsigned rest = time % PER_DAY;

    t->weekday = (days + 2) % 7;            // 1980-01-01 was a Tuesday
    unsigned year = 1980, month = 1;
    while (days >= days_in_year(year))
        days -= days_in_year(year++);
    while (days >= days_in_month(month, year))
        days -= days_in_month(month++, year);
    t->year  = year;
    t->month = month;
    t->day   = days + 1;

    t->hundredth = rest % PER_SECOND;   rest /= PER_SECOND;
    t->second    = rest % 60;           rest /= 60;
    t->minute    = rest % 60;
    t->hour      = rest / 60;
}

int clock_set_date(const struct date_time *t)
{
    if (t->year < 1980 || t->year > 2099 || t->month < 1 || t->month > 12
        || t->day < 1 || t->day > days_in_month(t->month, t->year))
        return ERR_INVALID;

    uint64_t days = t->day - 1;
    for (unsigned y = 1980; y < t->year; y++)
        days += days_in_year(y);
    for (unsigned m = 1; m < t->month; m++)
        days += days_in_month(m, t->year);
    set(days * PER_DAY + now() % PER_DAY);          // time stays the same
    return 0;
}

int clock_set_time(const struct date_time *t)
{
    if (t->hour > 23 || t->minute > 59 || t->second > 59
        || t->hundredth > 99)
        return ERR_INVALID;

    uint64_t time = now();
    set(time - time % PER_DAY                       // date stays the same
        + ((t->hour * 60 + t->minute) * 60 + t->second) * PER_SECOND
        + t->hundredth);
    return 0;
}

void clock_init(void)
{
    const struct date_time t = { .year = 2026, .month = 1, .day = 1 };
    set(0);
    clock_set_date(&t);
    clock_set_time(&t);
}

void clock_fat(uint16_t *date, uint16_t *time)
{
    struct date_time t;
    clock_get(&t);
    *date = (t.year - 1980) << 9 | t.month << 5 | t.day;
    *time = t.hour << 11 | t.minute << 5 | t.second / 2;
}
