// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// signal.h: signals, as far as they make sense here

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
typedef int sig_atomic_t;
typedef void (*__signal_handler)(int);

#define SIG_DFL ((__signal_handler)0)
#define SIG_IGN ((__signal_handler)1)
#define SIG_ERR ((__signal_handler)-1)

#define SIGINT  2
#define SIGILL  4
#define SIGABRT 6
#define SIGFPE  8
#define SIGSEGV 11
#define SIGTERM 15

// The system sends no signals, only raise() does. For Ctrl-C (SIGINT) SIG_IGN works: the
// program goes on. A handler for it is not possible and returns SIG_ERR, Ctrl-C then
// ends the program as always. key_break() from keyboard.h is the way to react to it
__signal_handler signal(int number, __signal_handler handler);
int raise(int number);

#ifdef __cplusplus
}
#endif
