// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// signal.c: see signal.h

#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include "internal.h"

static struct sigaction actions[NSIG];
static sigset_t blocked = 0, pending = 0;

// Ctrl-C is only a key, see termios.c
static int key_only = 0;

static int is_wrong(int number)
{
    if (number >= 1 && number < NSIG) return 0;
    errno = EINVAL;
    return 1;
}

static int is_ignored(int number)
{
    const __signal_handler handler = actions[number].sa_handler;
    return handler == SIG_IGN
           || (handler == SIG_DFL && (number == SIGCHLD || number == SIGCONT || number == SIGURG
                                      || number == SIGWINCH
                                      || (number >= SIGSTOP && number <= SIGTTOU)));
}

// The BDOS has to know who takes care of Ctrl-C
static void set_break(void)
{
    bdos_call(0x33, actions[SIGINT].sa_handler == SIG_DFL && !key_only ? BREAK_DEFAULT
                                                                       : BREAK_HANDLE);
}

void __break_is_key(int is_key)
{
    if (is_key == key_only) return;
    key_only = is_key;
    set_break();
}

int sigaction(int number, const struct sigaction *action, struct sigaction *old)
{
    if (is_wrong(number)) return -1;
    if (old) *old = actions[number];
    if (!action) return 0;
    if (number == SIGKILL || number == SIGSTOP) {
        errno = EINVAL;
        return -1;
    }
    const int changed = actions[number].sa_handler != action->sa_handler;
    actions[number] = *action;
    if (number == SIGINT && changed) set_break();
    return 0;
}

__signal_handler signal(int number, __signal_handler handler)
{
    struct sigaction action = { .sa_handler = handler, .sa_flags = SA_RESETHAND | SA_RESTART };
    struct sigaction old;
    return sigaction(number, &action, &old) == 0 ? old.sa_handler : SIG_ERR;
}

int raise(int number)
{
    if (is_wrong(number)) return -1;
    if (is_ignored(number)) return 0;
    if (blocked >> number & 1 && number != SIGKILL) {
        pending |= 1U << number;
        return 0;
    }
    const struct sigaction action = actions[number];
    if (action.sa_handler == SIG_DFL) {
        if (number != SIGINT) _exit(128 + number);
        bdos_call(0x33, BREAK_HANDLE);  // otherwise the next call would end us with another ^C
        bdos_call(0x33, BREAK_SET);     // as if a handler had never taken it, see fork()
        _exit(EXIT_BREAK);
    }
    if (action.sa_flags & SA_RESETHAND) {
        actions[number].sa_handler = SIG_DFL;
        if (number == SIGINT) set_break();
    }
    const sigset_t before = blocked;
    blocked |= action.sa_mask | (action.sa_flags & SA_NODEFER ? 0 : 1U << number);
    action.sa_handler(number);
    sigprocmask(SIG_SETMASK, &before, 0);
    return 0;
}

int kill(pid_t pid, int number)
{
    if (pid != 0 && pid != getpid() && pid != -getpid()) {
        errno = ESRCH;                  // all children have already ended
        return -1;
    }
    return number == 0 ? 0 : raise(number);
}

int sigprocmask(int how, const sigset_t *set, sigset_t *old)
{
    const sigset_t before = blocked;
    if (set) {
        switch (how) {
            case SIG_BLOCK:   blocked |= *set;  break;
            case SIG_UNBLOCK: blocked &= ~*set; break;
            case SIG_SETMASK: blocked = *set;   break;
            default:
                errno = EINVAL;
                return -1;
        }
    }
    if (old) *old = before;
    for (int i = 1; i < NSIG; i++)
        if ((pending & ~blocked) >> i & 1) {
            pending &= ~(1U << i);
            raise(i);
        }
    return 0;
}

int sigpending(sigset_t *set)
{
    *set = pending;
    return 0;
}

int __check_break(int reading)
{
    const __signal_handler handler = actions[SIGINT].sa_handler;
    if (handler == SIG_DFL || key_only || (handler == SIG_IGN && !reading)) return 0;
    if (!bdos_call(0x33, BREAK_QUERY)) return 0;
    const int restart = actions[SIGINT].sa_flags & SA_RESTART;
    bdos_call(0x33, BREAK_CLEAR);
    raise(SIGINT);
    return restart || handler == SIG_IGN ? 1 : -1;
}

void __save_mask(struct __sigjmp *env, int save)
{
    env->saved = save;
    env->mask = blocked;
}

void siglongjmp(sigjmp_buf env, int value)
{
    if (env->saved) sigprocmask(SIG_SETMASK, &env->mask, 0);
    longjmp(env->env, value);
}

const char *strsignal(int number)
{
    static const char names[][6] = {
        "", "HUP", "INT", "QUIT", "ILL", "TRAP", "ABRT", "BUS", "FPE", "KILL", "USR1", "SEGV",
        "USR2", "PIPE", "ALRM", "TERM", "", "CHLD", "CONT", "STOP", "TSTP", "TTIN", "TTOU", "URG",
        "", "", "", "", "WINCH",
    };
    static char text[24];
    if (number > 0 && number < (int)(sizeof names / sizeof *names) && *names[number])
        snprintf(text, sizeof text, "SIG%s", names[number]);
    else
        snprintf(text, sizeof text, "signal %d", number);
    return text;
}
