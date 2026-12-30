// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// string.h: only for lwIP in the kernel. Programs use the one in libc/include

#pragma once
#include <stddef.h>

void  *memcpy(void *dst, const void *src, size_t n);    // kernel/lib.c
void  *memset(void *dst, int value, size_t n);
void  *memmove(void *dst, const void *src, size_t n);   // port.c
int    memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strstr(const char *s, const char *part);
