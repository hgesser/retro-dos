// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// more.c: further functions, on top of the others in this directory

#include <math.h>

double log2(double x)
{
    int n;
    if (!(x > 0) || isinf(x)) return log(x);
    x = frexp(x, &n);                       // so powers of 2 are exact
    return x == 0.5 ? n - 1 : n + log(x) / M_LN2;
}

double exp2(double x)  { return pow(2, x); }

double log1p(double x)
{
    double u = 1 + x;
    return u == 1 || isinf(u) ? x : log(u) * x / (u - 1);
}

double cbrt(double x)
{
    if (x == 0 || !isfinite(x)) return x;
    double r = copysign(pow(fabs(x), 1.0 / 3), x);
    return r - (r * r * r - x) / (3 * r * r);
}

double asinh(double x)
{
    double a = fabs(x);
    if (a > 1e150) return copysign(log(a) + M_LN2, x);      // a * a would be too large
    return copysign(log1p(a + a * a / (1 + sqrt(a * a + 1))), x);
}

double acosh(double x)
{
    return x > 1e150 ? log(x) + M_LN2 : log1p(x - 1 + sqrt((x - 1) * (x + 1)));
}

double atanh(double x) { return log1p(2 * x / (1 - x)) / 2; }

double remainder(double x, double y)
{
    if (isnan(x) || isnan(y) || isinf(x) || y == 0) return NAN;
    if (isinf(y)) return x;
    double a = fabs(x), b = fabs(y);
    if (b < 1e300) a = fmod(a, 2 * b);      // keeps whether the quotient is odd
    if (a > b / 2) {
        a -= b;
        if (a >= b / 2) a -= b;
    }
    return signbit(x) ? -a : a;
}

double    nearbyint(double x) { return rint(x); }
long      lrint(double x)     { return (long)rint(x); }
long long llrint(double x)    { return (long long)rint(x); }
long long llround(double x)   { return lround(x); }
double    fdim(double a, double b) { return a > b ? a - b : isnan(a) || isnan(b) ? NAN : 0; }

float asinf(float x)           { return asin(x); }
float acosf(float x)           { return acos(x); }
float atan2f(float y, float x) { return atan2(y, x); }
float sinhf(float x)           { return sinh(x); }
float coshf(float x)           { return cosh(x); }
float tanhf(float x)           { return tanh(x); }
float exp2f(float x)           { return exp2(x); }
float log2f(float x)           { return log2(x); }
float log10f(float x)          { return log10(x); }
float cbrtf(float x)           { return cbrt(x); }
float hypotf(float a, float b) { return hypot(a, b); }
float truncf(float x)          { return trunc(x); }
float rintf(float x)           { return rint(x); }
long  lroundf(float x)         { return lround(x); }
long  lrintf(float x)          { return lrint(x); }
float fminf(float a, float b)  { return fmin(a, b); }
float fmaxf(float a, float b)  { return fmax(a, b); }
float copysignf(float x, float y) { return copysign(x, y); }
float ldexpf(float x, int n)   { return ldexp(x, n); }
float frexpf(float x, int *n)  { return frexp(x, n); }
float modff(float x, float *whole)
{
    double w, rest = modf(x, &w);
    *whole = w;
    return rest;
}
