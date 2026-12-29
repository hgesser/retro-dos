// Retro-DOS
// clock.c: Datum und Uhrzeit
//
// Der Pi 4 hat keine Uhr, die ohne Strom weiterläuft. Wir merken uns
// die Zeit beim Start und zählen mit dem Zähler des ARM-Kerns weiter.

#include "clock.h"

#define SECONDS_PER_DAY 86400

static uint64_t start_seconds;      // Zeit beim Stellen, ab 01.01.1980
static uint64_t start_counter;      // Zählerstand in diesem Moment

static uint64_t counter(void)
{
    uint64_t v;
    asm volatile("isb \n mrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static uint64_t counter_frequency(void)     // Schritte pro Sekunde
{
    uint64_t v;
    asm volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static unsigned days_in_year(unsigned year)     // 1980 bis 2099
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

void clock_init(void)
{
    uint64_t days = 0;
    for (unsigned y = 1980; y < 2026; y++)
        days += days_in_year(y);
    start_seconds = days * SECONDS_PER_DAY;
    start_counter = counter();
}

void clock_fat(uint16_t *date, uint16_t *time)
{
    uint64_t now = start_seconds
                   + (counter() - start_counter) / counter_frequency();
    unsigned days = now / SECONDS_PER_DAY;
    unsigned rest = now % SECONDS_PER_DAY;

    unsigned year = 1980, month = 1;
    while (days >= days_in_year(year))
        days -= days_in_year(year++);
    while (days >= days_in_month(month, year))
        days -= days_in_month(month++, year);

    *date = (year - 1980) << 9 | month << 5 | (days + 1);
    *time = rest / 3600 << 11 | rest / 60 % 60 << 5 | rest % 60 / 2;
}
