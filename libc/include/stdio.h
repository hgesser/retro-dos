// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// Without "b" in the mode a file is text: \r\n becomes \n when reading, the
// other way round when writing, and Ctrl-Z ends it
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdarg.h>
#include <stddef.h>
#include <sys/types.h>

#define EOF          (-1)
#define BUFSIZ       1024
#define FOPEN_MAX    20
#define FILENAME_MAX 260
#define SEEK_SET     0
#define SEEK_CUR     1
#define SEEK_END     2
#define _IOFBF       0
#define _IOLBF       1
#define _IONBF       2

typedef struct __file FILE;
typedef long fpos_t;

extern FILE __stdin, __stdout, __stderr;
#define stdin  (&__stdin)
#define stdout (&__stdout)
#define stderr (&__stderr)

FILE  *fopen(const char *name, const char *mode);
int    fclose(FILE *f);
int    fflush(FILE *f);                     // NULL = all
int    setvbuf(FILE *f, char *buf, int mode, size_t size);  // no effect
void   setbuf(FILE *f, char *buf);
int    fileno(FILE *f);

// What happens to the ends of lines. Files begin with TEXT_DOS, or with TEXT_NONE for "b"
#define TEXT_NONE 0                         // every byte as it is
#define TEXT_DOS  1                         // \n in the program is \r\n outside, Ctrl-Z = end
#define TEXT_UNIX 2                         // the same, but Ctrl-Z is a character, and a \r\n
                                            // of the program does not get another \r
void   __set_text(FILE *f, int text);

FILE  *fdopen(int handle, const char *mode);

size_t fread(void *buf, size_t size, size_t count, FILE *f);
size_t fwrite(const void *buf, size_t size, size_t count, FILE *f);
int    fgetc(FILE *f);
int    fputc(int c, FILE *f);
int    ungetc(int c, FILE *f);
char  *fgets(char *buf, int size, FILE *f);
int    fputs(const char *s, FILE *f);
int    getchar(void);
int    putchar(int c);
int    puts(const char *s);
#define getc fgetc
#define putc fputc

int    fseek(FILE *f, long offset, int from);
long   ftell(FILE *f);
void   rewind(FILE *f);
int    fgetpos(FILE *f, fpos_t *pos);
int    fsetpos(FILE *f, const fpos_t *pos);
int    feof(FILE *f);
int    ferror(FILE *f);
void   clearerr(FILE *f);

int    remove(const char *name);
int    rename(const char *from, const char *to);
void   perror(const char *s);

// Everything except %a and long double
#define __PRINTF(a, b) __attribute__((format(printf, a, b)))
int    printf(const char *format, ...) __PRINTF(1, 2);
int    fprintf(FILE *f, const char *format, ...) __PRINTF(2, 3);
int    sprintf(char *buf, const char *format, ...) __PRINTF(2, 3);
int    snprintf(char *buf, size_t size, const char *format, ...) __PRINTF(3, 4);
int    vprintf(const char *format, va_list args);
int    vfprintf(FILE *f, const char *format, va_list args);
int    vsprintf(char *buf, const char *format, va_list args);
int    vsnprintf(char *buf, size_t size, const char *format, va_list args);
// Result in new memory, which the caller frees. -1 = none available
int    asprintf(char **result, const char *format, ...) __PRINTF(2, 3);
int    vasprintf(char **result, const char *format, va_list args);
#define __SCANF(a, b)  __attribute__((format(scanf, a, b)))
int    scanf(const char *format, ...) __SCANF(1, 2);
int    fscanf(FILE *f, const char *format, ...) __SCANF(2, 3);
int    sscanf(const char *s, const char *format, ...) __SCANF(2, 3);
int    vscanf(const char *format, va_list args);
int    vfscanf(FILE *f, const char *format, va_list args);
int    vsscanf(const char *s, const char *format, va_list args);

// Read the output of a command ("r") or write its input ("w"), see popen.c. pclose() returns
// its exit code
FILE  *popen(const char *command, const char *mode);
int    pclose(FILE *f);

// Read a line with its end, *line grows with realloc(). -1 = end of the file
ssize_t getline(char **line, size_t *size, FILE *f);
ssize_t getdelim(char **line, size_t *size, int end, FILE *f);

#ifdef __cplusplus
}
#endif
