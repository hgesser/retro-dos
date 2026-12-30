// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

typedef uint64_t jmp_buf[22];       // x19 to x30, stack pointer, d8 to d15

int setjmp(jmp_buf env) __attribute__((returns_twice));
[[noreturn]] void longjmp(jmp_buf env, int value);
