// parser.c: calculates with + - * / ^, brackets and some functions. See calc.c

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "parser.h"

static const char *s;               // the next character
static int wrong;                   // something was not understood

static double sum(void);

static int next_is(char c)
{
    while (isspace((unsigned char)*s)) s++;
    if (*s != c) return 0;
    s++;
    return 1;
}

static const struct {
    const char *name;
    double (*function)(double);
} functions[] = {
    { "sqrt", sqrt }, { "sin", sin }, { "cos", cos }, { "tan", tan }, { "log", log },
    { "exp", exp }, { "abs", fabs },
};

// A number, pi, a function or something in brackets
static double value(void)
{
    if (next_is('-')) return -value();
    if (next_is('(')) {
        double x = sum();
        if (!next_is(')')) wrong = 1;
        return x;
    }
    if (isalpha((unsigned char)*s)) {
        size_t n = strspn(s, "abcdefghijklmnopqrstuvwxyz");
        if (n == 2 && strncmp(s, "pi", 2) == 0) {
            s += 2;
            return acos(-1);
        }
        for (size_t i = 0; i < sizeof functions / sizeof functions[0]; i++) {
            if (strlen(functions[i].name) != n || strncmp(s, functions[i].name, n)) continue;
            s += n;
            return functions[i].function(value());
        }
    }
    char *end;
    double x = strtod(s, &end);
    if (end == s) wrong = 1;
    else          s = end;
    return x;
}

static double power(void)
{
    double x = value();
    return !wrong && next_is('^') ? pow(x, power()) : x;
}

static double product(void)
{
    double x = power();
    while (!wrong) {
        if      (next_is('*')) x *= power();
        else if (next_is('/')) x /= power();
        else break;
    }
    return x;
}

static double sum(void)
{
    double x = product();
    while (!wrong) {
        if      (next_is('+')) x += product();
        else if (next_is('-')) x -= product();
        else break;
    }
    return x;
}

int calculate(const char *text, double *result)
{
    s = text;
    wrong = 0;
    *result = sum();
    while (isspace((unsigned char)*s)) s++;
    return wrong || *s ? (int)(s - text) + 1 : 0;
}
