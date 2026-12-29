// Retro-DOS, C-Bibliothek
// libm.h: Hilfsmakros für die Dateien aus musl in diesem Ordner,
// gekürzt aus src/internal/libm.h von musl 1.1.21, siehe COPYRIGHT

#pragma once
#include <float.h>
#include <math.h>
#include <stdint.h>

// Rechnung ausführen, auch wenn niemand das Ergebnis braucht
#define FORCE_EVAL(x) do {                        \
    volatile double __x;                          \
    __x = (x);                                    \
    (void)__x;                                    \
} while (0)

// Zugriff auf die beiden Hälften eines double
#define EXTRACT_WORDS(hi, lo, d) do {             \
    union { double f; uint64_t i; } __u;          \
    __u.f = (d);                                  \
    (hi) = __u.i >> 32;                           \
    (lo) = (uint32_t)__u.i;                       \
} while (0)

#define GET_HIGH_WORD(hi, d) do {                 \
    union { double f; uint64_t i; } __u;          \
    __u.f = (d);                                  \
    (hi) = __u.i >> 32;                           \
} while (0)

#define GET_LOW_WORD(lo, d) do {                  \
    union { double f; uint64_t i; } __u;          \
    __u.f = (d);                                  \
    (lo) = (uint32_t)__u.i;                       \
} while (0)

#define INSERT_WORDS(d, hi, lo) do {              \
    union { double f; uint64_t i; } __u;          \
    __u.i = (uint64_t)(hi) << 32 | (uint32_t)(lo);\
    (d) = __u.f;                                  \
} while (0)

#define SET_HIGH_WORD(d, hi) do {                 \
    union { double f; uint64_t i; } __u;          \
    __u.f = (d);                                  \
    __u.i &= 0xffffffff;                          \
    __u.i |= (uint64_t)(hi) << 32;                \
    (d) = __u.f;                                  \
} while (0)

#define SET_LOW_WORD(d, lo) do {                  \
    union { double f; uint64_t i; } __u;          \
    __u.f = (d);                                  \
    __u.i &= 0xffffffff00000000ull;               \
    __u.i |= (uint32_t)(lo);                      \
    (d) = __u.f;                                  \
} while (0)

int    __rem_pio2_large(double *, double *, int, int, int);
int    __rem_pio2(double, double *);
double __sin(double, double, int);
double __cos(double, double);
double __tan(double, double, int);
double __expo2(double);
