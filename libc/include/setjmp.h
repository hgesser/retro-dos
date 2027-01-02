// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

typedef uint64_t jmp_buf[22];       // x19 to x30, stack pointer, d8 to d15

int setjmp(jmp_buf env) __attribute__((returns_twice));
[[noreturn]] void longjmp(jmp_buf env, int value);

// These also remember which signals are blocked, if save is not 0. So a handler may leave
// with siglongjmp(), but not with longjmp()
typedef struct __sigjmp { jmp_buf env; unsigned mask; int saved; } sigjmp_buf[1];
void __save_mask(struct __sigjmp *env, int save);
#define sigsetjmp(e, save) (__save_mask(e, save), setjmp((e)->env))
[[noreturn]] void siglongjmp(sigjmp_buf env, int value);

#ifdef __cplusplus
}
#endif
