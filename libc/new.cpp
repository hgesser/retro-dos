// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// new.cpp: memory for programs in C++. There are no exceptions, so without memory
// "new" returns 0

#include <stddef.h>
#include <stdlib.h>

void *operator new(size_t n)                 { return malloc(n); }
void *operator new[](size_t n)               { return malloc(n); }
void operator delete(void *p) noexcept           { free(p); }
void operator delete[](void *p) noexcept         { free(p); }
void operator delete(void *p, size_t) noexcept   { free(p); }
void operator delete[](void *p, size_t) noexcept { free(p); }

// Somebody has called a function that a class does not have
extern "C" void __cxa_pure_virtual(void)
{
    abort();
}
