// Retro-DOS: für libmagic, siehe unix.c. Signale gibt es hier nicht
#pragma once
typedef void (*sig_t)(int);
#define SIGPIPE 13
#define SIG_IGN ((sig_t)1)

struct sigaction {
    sig_t sa_handler;
    int   sa_mask, sa_flags;
};
static inline int sigemptyset(int *set) { return *set = 0; }
static inline int sigaction(int, const struct sigaction *, struct sigaction *)
{
    return 0;
}
