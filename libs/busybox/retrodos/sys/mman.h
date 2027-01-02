/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   sys/mman.h: only memory without a file, and nobody gives it back */
#pragma once
#include <stdlib.h>
#define PROT_READ     1
#define PROT_WRITE    2
#define MAP_PRIVATE   1
#define MAP_ANONYMOUS 2
#define MAP_FAILED    ((void *)-1)
static inline void *mmap(void *, size_t size, int, int flags, int, off_t)
{
    void *p = flags & MAP_ANONYMOUS ? calloc(size, 1) : 0;
    return p ? p : MAP_FAILED;
}
static inline int munmap(void *, size_t) { return 0; }
