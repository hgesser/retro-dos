// Retro-DOS, C library
#pragma once
#include <stdint.h>

typedef uint64_t jmp_buf[22];       // x19 to x30, stack pointer, d8 to d15

int setjmp(jmp_buf env) __attribute__((returns_twice));
[[noreturn]] void longjmp(jmp_buf env, int value);
