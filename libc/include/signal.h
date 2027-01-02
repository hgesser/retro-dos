// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// signal.h: signals as in Unix, as far as they make sense here

#pragma once
#ifdef __cplusplus
extern "C" {
#endif
#include <sys/types.h>

typedef int sig_atomic_t;
typedef unsigned sigset_t;              // bit n: signal n
typedef void (*__signal_handler)(int);

#define SIG_DFL ((__signal_handler)0)
#define SIG_IGN ((__signal_handler)1)
#define SIG_ERR ((__signal_handler)-1)

#define SIGHUP   1
#define SIGINT   2
#define SIGQUIT  3
#define SIGILL   4
#define SIGTRAP  5
#define SIGABRT  6
#define SIGBUS   7
#define SIGFPE   8
#define SIGKILL  9
#define SIGUSR1  10
#define SIGSEGV  11
#define SIGUSR2  12
#define SIGPIPE  13
#define SIGALRM  14
#define SIGTERM  15
#define SIGCHLD  17
#define SIGCONT  18
#define SIGSTOP  19
#define SIGTSTP  20
#define SIGTTIN  21
#define SIGTTOU  22
#define SIGURG   23
#define SIGWINCH 28
#define NSIG     32

// The system itself only sends SIGINT for Ctrl-C and SIGCHLD when a child of fork() has
// ended. All others come from raise() and kill() of the program itself. Errors such as a wrong
// address end the program without SIGSEGV.
//
// A handler for Ctrl-C runs when the program reads, writes, sleeps, waits for a child or asks
// for keys, not in the middle of a calculation. Without a handler Ctrl-C ends the program, with
// SIG_IGN it goes on. Programs with key_read() from keyboard.h get Ctrl-C as a key instead
__signal_handler signal(int number, __signal_handler handler);      // only for one time
int raise(int number);
int kill(pid_t pid, int number);        // only to itself. 0 = does it exist?

struct sigaction {
    union {
        __signal_handler sa_handler;
        void (*sa_sigaction)(int, void *, void *);      // gets null pointers
    };
    sigset_t sa_mask;                   // these have to wait for the end of the handler
    int      sa_flags;
};
#define SA_RESTART   1                  // otherwise read() fails with EINTR
#define SA_RESETHAND 2                  // only for one time
#define SA_NODEFER   4                  // the handler may be interrupted by the same signal
#define SA_NOCLDSTOP 0                  // these three change nothing
#define SA_NOCLDWAIT 0
#define SA_SIGINFO   0
int sigaction(int number, const struct sigaction *action, struct sigaction *old);

#define SIG_BLOCK   0
#define SIG_UNBLOCK 1
#define SIG_SETMASK 2
int sigprocmask(int how, const sigset_t *set, sigset_t *old);
int sigpending(sigset_t *set);

static inline int sigemptyset(sigset_t *set) { *set = 0; return 0; }
static inline int sigfillset(sigset_t *set)  { *set = ~0U; return 0; }
static inline int sigaddset(sigset_t *set, int number) { *set |= 1U << number; return 0; }
static inline int sigdelset(sigset_t *set, int number) { *set &= ~(1U << number); return 0; }
static inline int sigismember(const sigset_t *set, int number) { return *set >> number & 1; }

const char *strsignal(int number);

#ifdef __cplusplus
}
#endif
