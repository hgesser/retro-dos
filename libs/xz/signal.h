// Retro-DOS
// signal.h: mythread.h of liblzma asks for this, there are no signals here
#pragma once
typedef int sigset_t;
static inline int sigprocmask(int how, const sigset_t *set, sigset_t *old)
{
    (void)how, (void)set, (void)old;
    return 0;
}
