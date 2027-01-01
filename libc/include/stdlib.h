// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

#define EXIT_SUCCESS 0
#define EXIT_FAILURE 1
#define RAND_MAX     32767

typedef struct { int  quot, rem; } div_t;
typedef struct { long quot, rem; } ldiv_t;

void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *p, size_t size);
void  free(void *p);

[[noreturn]] void exit(int code);
[[noreturn]] void _exit(int code);          // without atexit and fflush
[[noreturn]] void abort(void);
int   atexit(void (*function)(void));
char *getenv(const char *name);
int   setenv(const char *name, const char *value, int overwrite);
int   system(const char *command);          // with COMMAND.COM, NULL = is it
                                            // possible?

int   atoi(const char *s);
long  atol(const char *s);
long  strtol(const char *s, char **end, int base);
unsigned long strtoul(const char *s, char **end, int base);
#define strtoll  strtol              // long already has 64 bits
#define strtoull strtoul
// A character is always one byte, see wchar.h
#define MB_CUR_MAX 1
int    mbtowc(wchar_t *dst, const char *s, size_t n);

double strtod(const char *s, char **end);
float  strtof(const char *s, char **end);
double atof(const char *s);
long double strtold(const char *s, char **end);    // only as accurate as strtod

// The full path of a file, which must exist. full = NULL: in new memory
char  *realpath(const char *path, char *full);

int    abs(int n);
long   labs(long n);
div_t  div(int a, int b);
ldiv_t ldiv(long a, long b);
int    rand(void);
void   srand(unsigned seed);

void  qsort(void *base, size_t count, size_t size,
            int (*compare)(const void *, const void *));
void *bsearch(const void *key, const void *base, size_t count, size_t size,
              int (*compare)(const void *, const void *));

// not part of the standard, but every DOS compiler had them
extern int    __argc;
extern char **__argv;
extern unsigned _stklen;            // size of the stack, see start.c
size_t coreleft(void);              // free memory in bytes
char *itoa(int n, char *buf, int base);
char *ltoa(long n, char *buf, int base);
char *ultoa(unsigned long n, char *buf, int base);

typedef struct { long long quot, rem; } lldiv_t;
long long atoll(const char *s);
long long llabs(long long n);
lldiv_t   lldiv(long long a, long long b);
long  random(void);
void  srandom(unsigned seed);
int   putenv(char *text);
int   unsetenv(const char *name);

#ifdef __cplusplus
}
#endif
