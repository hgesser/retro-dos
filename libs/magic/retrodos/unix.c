// Retro-DOS
// unix.c: for rare compressors libmagic starts other programs. This is not
// possible here, and these functions say so. libmagic unpacks gzip, bzip2 and
// xz with our libraries, without going this way

#include <errno.h>
#include <sys/wait.h>
#include "unix.h"

static int missing(void)
{
    errno = ENOSYS;
    return -1;
}

pid_t fork(void)                                { return missing(); }
pid_t vfork(void)                               { return missing(); }
int   pipe(int *)                               { return missing(); }
int   dup2(int, int)                            { return missing(); }
int   execvp(const char *, char *const *)       { return missing(); }
int   mkstemp(char *)                           { return missing(); }
pid_t waitpid(pid_t, int *, int)                { return missing(); }
mode_t umask(mode_t)                            { return 0; }
