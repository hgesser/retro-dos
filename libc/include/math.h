// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

typedef float  float_t;
typedef double double_t;

#ifdef __TINYC__
// TCC does not have these functions built in
#define HUGE_VAL 1e500
#define INFINITY 1e50f
#define NAN      (0.0f / 0.0f)
static inline unsigned long __float_bits(double x)
{
    union { double x; unsigned long bits; } u;
    u.x = x;
    return u.bits;
}
static inline int __float_nan(double x) { return x != x; }
#define isnan(x)    __float_nan(x)
#define isinf(x)    (__float_bits(x) << 1 == 0x7FFUL << 53)
#define isfinite(x) (__float_bits(x) << 1 < 0x7FFUL << 53)
#define signbit(x)  ((int)(__float_bits(x) >> 63))

#define isunordered(x, y)    (isnan(x) || isnan(y))
#define isgreater(x, y)      ((x) > (y))
#define isgreaterequal(x, y) ((x) >= (y))
#define isless(x, y)         ((x) < (y))
#define islessequal(x, y)    ((x) <= (y))
#else
#define HUGE_VAL __builtin_huge_val()
#ifndef INFINITY                        // also in float.h
#define INFINITY (__builtin_inff())
#define NAN      (__builtin_nanf(""))
#endif

#define isnan(x)    __builtin_isnan(x)
#define isinf(x)    __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x)  __builtin_signbit(x)

// Comparisons that report no error even with NAN
#define isunordered(x, y)    __builtin_isunordered(x, y)
#define isgreater(x, y)      __builtin_isgreater(x, y)
#define isgreaterequal(x, y) __builtin_isgreaterequal(x, y)
#define isless(x, y)         __builtin_isless(x, y)
#define islessequal(x, y)    __builtin_islessequal(x, y)
#endif

#define M_E     2.7182818284590452354
#define M_LN2   0.69314718055994530942
#define M_LN10  2.30258509299404568402
#define M_PI    3.14159265358979323846
#define M_PI_2  1.57079632679489661923
#define M_PI_4  0.78539816339744830962
#define M_SQRT2 1.41421356237309504880

double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);
double sinh(double x);
double cosh(double x);
double tanh(double x);

double exp(double x);
double expm1(double x);                 // exp(x) - 1
double log(double x);
double log10(double x);
double pow(double x, double y);
double sqrt(double x);
double hypot(double a, double b);

double fabs(double x);
double floor(double x);
double ceil(double x);
double trunc(double x);
double round(double x);
double rint(double x);
long   lround(double x);
double fmod(double x, double y);
double modf(double x, double *whole);
double frexp(double x, int *exponent);
double ldexp(double x, int n);          // x * 2 to the power of n
double scalbn(double x, int n);
long double ldexpl(long double x, int n);
double copysign(double x, double y);
double fmin(double a, double b);
double fmax(double a, double b);

float  sqrtf(float x);
float  fabsf(float x);
float  floorf(float x);
float  ceilf(float x);
float  roundf(float x);
float  sinf(float x);
float  cosf(float x);
float  tanf(float x);
float  atanf(float x);
float  expf(float x);
float  logf(float x);
float  powf(float x, float y);
float  fmodf(float x, float y);

#ifdef __cplusplus
}
#endif
