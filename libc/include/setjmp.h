// Retro-DOS, C-Bibliothek
#pragma once
#include <stdint.h>

typedef uint64_t jmp_buf[22];       // x19 bis x30, Stackzeiger, d8 bis d15

int setjmp(jmp_buf env) __attribute__((returns_twice));
[[noreturn]] void longjmp(jmp_buf env, int value);
