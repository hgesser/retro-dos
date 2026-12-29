// Retro-DOS
// signal.h: mythread.h von liblzma verlangt das, Signale gibt es hier nicht
#pragma once
typedef int sigset_t;
static inline int sigprocmask(int how, const sigset_t *set, sigset_t *old)
{
    (void)how, (void)set, (void)old;
    return 0;
}
