// Retro-DOS, C-Bibliothek
// basic.c: Funktionen, für die der Prozessor eigene Befehle hat, und
// einfache Ergänzungen

#include <math.h>
#include <stdint.h>

#define ONE_INSTRUCTION(name, instruction)                  \
    double name(double x)                                   \
    {                                                       \
        asm(instruction " %d0, %d1" : "=w"(x) : "w"(x));    \
        return x;                                           \
    }

ONE_INSTRUCTION(sqrt,  "fsqrt")
ONE_INSTRUCTION(fabs,  "fabs")
ONE_INSTRUCTION(floor, "frintm")        // zur nächsten ganzen Zahl abwärts
ONE_INSTRUCTION(ceil,  "frintp")        // aufwärts
ONE_INSTRUCTION(trunc, "frintz")        // zur Null
ONE_INSTRUCTION(round, "frinta")        // zur nächsten, 0.5 weg von der Null
ONE_INSTRUCTION(rint,  "frintx")        // zur nächsten, 0.5 zur geraden

long lround(double x) { return (long)round(x); }

double copysign(double x, double y) { return __builtin_copysign(x, y); }

double fmin(double a, double b)
{
    return isnan(a) ? b : isnan(b) || a < b ? a : b;
}

double fmax(double a, double b)
{
    return isnan(a) ? b : isnan(b) || a > b ? a : b;
}

double ldexp(double x, int n) { return scalbn(x, n); }

double modf(double x, double *whole)
{
    *whole = trunc(x);
    return copysign(isinf(x) ? 0 : x - *whole, x);
}

// Größere Zahl ausklammern, damit das Quadrat nicht überläuft
double hypot(double a, double b)
{
    a = fabs(a);
    b = fabs(b);
    if (isinf(a) || isinf(b)) return INFINITY;
    double big = fmax(a, b), small = fmin(a, b);
    if (big == 0 || isnan(a) || isnan(b)) return a + b;
    small /= big;
    return big * sqrt(1 + small * small);
}

// Mit float rechnet hier niemand schneller
float sqrtf(float x)          { return (float)sqrt(x); }
float fabsf(float x)          { return (float)fabs(x); }
float floorf(float x)         { return (float)floor(x); }
float ceilf(float x)          { return (float)ceil(x); }
float roundf(float x)         { return (float)round(x); }
float sinf(float x)           { return (float)sin(x); }
float cosf(float x)           { return (float)cos(x); }
float tanf(float x)           { return (float)tan(x); }
float atanf(float x)          { return (float)atan(x); }
float expf(float x)           { return (float)exp(x); }
float logf(float x)           { return (float)log(x); }
float powf(float x, float y)  { return (float)pow(x, y); }
float fmodf(float x, float y) { return (float)fmod(x, y); }
