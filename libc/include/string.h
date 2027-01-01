// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stddef.h>

void  *memcpy(void *dst, const void *src, size_t n);
void  *memmove(void *dst, const void *src, size_t n);
void  *memset(void *dst, int value, size_t n);
int    memcmp(const void *a, const void *b, size_t n);
void  *memchr(const void *s, int c, size_t n);

size_t strlen(const char *s);
char  *strcpy(char *dst, const char *src);
char  *strncpy(char *dst, const char *src, size_t n);
char  *strcat(char *dst, const char *src);
char  *strncat(char *dst, const char *src, size_t n);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strchr(const char *s, int c);
char  *strrchr(const char *s, int c);
char  *strstr(const char *s, const char *what);
size_t strspn(const char *s, const char *set);
size_t strcspn(const char *s, const char *set);
char  *strpbrk(const char *s, const char *set);
char  *strtok(char *s, const char *set);
char  *strdup(const char *s);
char  *strndup(const char *s, size_t n);
char  *strerror(int error);

// not part of the standard, but every DOS compiler had them
int    stricmp(const char *a, const char *b);       // ignores case
int    strnicmp(const char *a, const char *b, size_t n);
char  *strupr(char *s);
char  *strlwr(char *s);
#define strcmpi     stricmp
#define strcasecmp  stricmp
#define strncasecmp strnicmp

size_t strnlen(const char *s, size_t n);
char  *stpcpy(char *dst, const char *src);          // returns the end of dst
size_t strlcpy(char *dst, const char *src, size_t size);
size_t strlcat(char *dst, const char *src, size_t size);
char  *strtok_r(char *s, const char *set, char **rest);
char  *strsep(char **rest, const char *set);
char  *strcasestr(const char *s, const char *what);
int    strcoll(const char *a, const char *b);       // the same as strcmp()
void  *memmem(const void *data, size_t size, const void *what, size_t n);
void  *memrchr(const void *s, int c, size_t n);
void  *memccpy(void *dst, const void *src, int c, size_t n);

#ifdef __cplusplus
}
#endif
