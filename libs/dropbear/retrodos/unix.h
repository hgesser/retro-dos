// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// unix.h: the part of Unix that Dropbear needs. The other headers here only have the
// names it looks for. Some functions of our C library first go to those with __wrap_
// in front of their names in unix.c, see tools/ssh/build.mk

#pragma once
#undef ENV_SIZE                     // Dropbear has something else with this name
#include <dir.h>
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <setjmp.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>

// Our C library has these, too, but there a child runs to its end before the parent goes on.
// Dropbear needs both at once, see process.c
#define fork    dropbear_fork
#define pipe    dropbear_pipe
#define dup2    dropbear_dup2
#define waitpid dropbear_waitpid
#define execv   dropbear_execv
#define execvp  dropbear_execvp
#define dup     dropbear_dup
#define fcntl   dropbear_fcntl
#define signal  dropbear_signal
#define kill    dropbear_kill
#define ioctl   dropbear_ioctl
#define tcgetattr dropbear_tcgetattr
#define tcsetattr dropbear_tcsetattr

typedef unsigned uid_t, gid_t, socklen_t;
typedef long suseconds_t;
typedef unsigned u_int;
typedef unsigned long u_long;

// ---- Errors ----

#define ENOTDIR     20
#define ENOSYS      38
#define EAGAIN      11
#define EWOULDBLOCK EAGAIN
#define EPIPE       32
#define EROFS       30
#define EINPROGRESS 115
#define NET_ERRNO   1000            // 1000 - ERR_... of the network

// ---- Files ----

#define STDIN_FILENO  0
#define STDOUT_FILENO 1
#define STDERR_FILENO 2
#define O_NOFOLLOW 0
#define S_IRWXU 0700
#define S_IRUSR 0400
#define S_IWUSR 0200
#define S_IRWXG 0070
#define S_IRWXO 0007
#define S_ISUID 04000
#define S_ISGID 02000
#define S_ISVTX 01000
#define F_OK 0

#define mkdir(path, mode) mkdir(path)
int     dup(int fd);
int     pipe(int fds[2]);
static inline int fcntl(int fd, int what, ...) { (void)fd, (void)what; return 0; }

// ---- Time ----

struct timeval { long tv_sec, tv_usec; };
#define CLOCK_MONOTONIC 1
const char *unix_path(const char *path);    // ~/.ssh is another directory without HOME
int gettimeofday(struct timeval *t, void *zone);
int clock_gettime(int clock, struct timespec *t);
int nanosleep(const struct timespec *t, struct timespec *rest);
static inline unsigned sleep(unsigned seconds)
{
    return nanosleep(&(struct timespec){ .tv_sec = seconds }, 0);
}
unsigned alarm(unsigned seconds);
#define timerisset(t) ((t)->tv_sec || (t)->tv_usec)
#define timercmp(a, b, how) ((a)->tv_sec == (b)->tv_sec ? (a)->tv_usec how (b)->tv_usec \
                                                        : (a)->tv_sec how (b)->tv_sec)

// ---- Waiting ----

#define FD_SETSIZE 128
typedef struct { uint64_t bits[FD_SETSIZE / 64]; } fd_set;
#define FD_ZERO(set)      memset(set, 0, sizeof(fd_set))
#define FD_SET(fd, set)   ((set)->bits[(fd) / 64] |= 1UL << (fd) % 64)
#define FD_CLR(fd, set)   ((set)->bits[(fd) / 64] &= ~(1UL << (fd) % 64))
#define FD_ISSET(fd, set) ((set)->bits[(fd) / 64] >> (fd) % 64 & 1)
int select(int count, fd_set *in, fd_set *out, fd_set *error, struct timeval *timeout);

// More files, for the server: the session and what a visitor copies, see server.c. While
// there are such ones, select() does not ask the kernel all the time, because the other
// core needs it, too
struct special_file {
    int first, count;                   // numbers
    ssize_t (*read)(int fd, void *data, size_t size);
    ssize_t (*write)(int fd, const void *data, size_t size);
    int (*ready)(int fd, int write);
    int (*close)(int fd);
};
extern const struct special_file *special_file;

// ---- Sockets ----

#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_INET   2
#define AF_INET6  10
#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX   AF_UNIX
#define SOCK_STREAM 1
#define IPPROTO_IP  0
#define IPPROTO_TCP 6
#define IPPROTO_IPV6 41
#define TCP_NODELAY 1
#define SOL_SOCKET  1
#define SO_REUSEADDR 2
#define SO_ERROR    4
#define SHUT_RD     0
#define SHUT_WR     1
#define SHUT_RDWR   2
#define INADDR_ANY  0
#define UIO_MAXIOV  16
#define MAXHOSTNAMELEN 256

typedef unsigned short sa_family_t;
struct in_addr  { uint32_t s_addr; };
struct in6_addr { uint8_t s6_addr[16]; };
struct sockaddr { sa_family_t sa_family; char sa_data[14]; };
struct sockaddr_in {
    sa_family_t sin_family;
    uint16_t sin_port;
    struct in_addr sin_addr;
};
struct sockaddr_in6 {
    sa_family_t sin6_family;
    uint16_t sin6_port;
    struct in6_addr sin6_addr;
};
struct sockaddr_un { sa_family_t sun_family; char sun_path[108]; };
struct sockaddr_storage { sa_family_t ss_family; char data[126]; };
struct iovec { void *iov_base; size_t iov_len; };

static inline uint16_t htons(uint16_t n) { return n << 8 | n >> 8; }
#define ntohs htons
static inline uint32_t htonl(uint32_t n) { return __builtin_bswap32(n); }
#define ntohl htonl

int socket(int family, int type, int protocol);
int connect(int fd, const struct sockaddr *address, socklen_t size);
int socket_accepted(int tcp);           // a connection from function 118h as a file
int getpeername(int fd, struct sockaddr *address, socklen_t *size);
int getsockopt(int fd, int level, int name, void *value, socklen_t *size);
static inline int setsockopt(int fd, int level, int name, const void *value, socklen_t size)
{
    (void)fd, (void)level, (void)name, (void)value, (void)size;
    return 0;
}
// We never wait for others
static inline int bind(int fd, const struct sockaddr *address, socklen_t size)
{
    (void)fd, (void)address, (void)size;
    return -1;
}
static inline int listen(int fd, int count) { (void)fd, (void)count; return -1; }
static inline int accept(int fd, struct sockaddr *address, socklen_t *size)
{
    (void)fd, (void)address, (void)size;
    return -1;
}
static inline int getsockname(int fd, struct sockaddr *address, socklen_t *size)
{
    (void)fd, (void)address, (void)size;
    return -1;
}
static inline int shutdown(int fd, int how) { (void)fd, (void)how; return 0; }

// ---- Names ----

#define AI_PASSIVE     1
#define NI_NUMERICHOST 1
#define NI_NUMERICSERV 2
#define NI_MAXHOST     256
#define NI_MAXSERV     32
#define EAI_FAIL       4
struct addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol;
    socklen_t ai_addrlen;
    struct sockaddr *ai_addr;
    char *ai_canonname;
    struct addrinfo *ai_next;
};
int  getaddrinfo(const char *host, const char *port, const struct addrinfo *hints,
                 struct addrinfo **result);
void freeaddrinfo(struct addrinfo *a);
const char *gai_strerror(int error);
int  getnameinfo(const struct sockaddr *address, socklen_t size, char *host, socklen_t room,
                 char *port, socklen_t port_room, int flags);

// ---- Terminal ----

typedef unsigned tcflag_t;
typedef unsigned char cc_t;
enum { VINTR, VQUIT, VERASE, VKILL, VEOF, VTIME, VMIN, VSTART, VSTOP, VSUSP, VEOL,
       VREPRINT, VDISCARD, VWERASE, VLNEXT, VEOL2, NCCS };
struct termios {
    tcflag_t c_iflag, c_oflag, c_cflag, c_lflag;
    cc_t c_cc[NCCS];
};
#define IGNPAR  0000004
#define PARMRK  0000010
#define INPCK   0000020
#define ISTRIP  0000040
#define INLCR   0000100
#define IGNCR   0000200
#define ICRNL   0000400
#define IXON    0002000
#define IXANY   0004000
#define IXOFF   0010000
#define IMAXBEL 0020000
#define IUTF8   0040000
#define OPOST   0000001
#define ONLCR   0000004
#define OCRNL   0000010
#define ONOCR   0000020
#define ONLRET  0000040
#define CS7     0000040
#define CS8     0000060
#define PARENB  0000400
#define PARODD  0001000
#define ISIG    0000001
#define ICANON  0000002
#define ECHO    0000010
#define ECHOE   0000020
#define ECHOK   0000040
#define ECHONL  0000100
#define NOFLSH  0000200
#define TOSTOP  0000400
#define ECHOCTL 0001000
#define ECHOKE  0004000
#define PENDIN  0040000
#define IEXTEN  0100000
#define TCSADRAIN 1
#define TIOCGWINSZ 1
struct winsize { unsigned short ws_row, ws_col, ws_xpixel, ws_ypixel; };
int tcgetattr(int fd, struct termios *t);
int tcsetattr(int fd, int when, const struct termios *t);
int ioctl(int fd, int what, ...);
char *getpass(const char *prompt);          // valid until the next call

// ---- Users ----

struct passwd {
    char *pw_name, *pw_passwd, *pw_dir, *pw_shell;
    uid_t pw_uid;
    gid_t pw_gid;
};
struct passwd *getpwuid(uid_t uid);
struct passwd *getpwnam(const char *name);  // everybody exists, only the key counts
char *getusershell(void);
static inline void setusershell(void) { }
static inline void endusershell(void) { }
static inline uid_t getuid(void) { return 0; }
static inline uid_t geteuid(void) { return 0; }
static inline gid_t getgid(void) { return 0; }
static inline int setuid(uid_t uid) { (void)uid; return 0; }
static inline int setgid(gid_t gid) { (void)gid; return 0; }
static inline int initgroups(const char *name, gid_t gid) { (void)name, (void)gid; return 0; }
static inline int getgroups(int count, gid_t *groups)
{
    (void)count, (void)groups;
    errno = ENOSYS;                     // Dropbear asks whether there is only one user
    return -1;
}

// ---- Processes and signals: there is only scp, which starts ssh, see process.h ----

#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)
enum { SIGHUP = 1, SIGINT, SIGQUIT, SIGILL, SIGTRAP, SIGABRT, SIGBUS, SIGFPE, SIGKILL,
       SIGUSR1, SIGSEGV, SIGUSR2, SIGPIPE, SIGALRM, SIGTERM, SIGCHLD = 17, SIGTSTP = 20,
       SIGWINCH = 28 };
typedef int sig_atomic_t;
void (*signal(int number, void (*handler)(int)))(int);     // only SIGALRM
#define RLIMIT_CORE 4
struct rlimit { unsigned long rlim_cur, rlim_max; };
#define getrlimit(what, limit) 0
#define setrlimit(what, limit) 0
static inline pid_t getpgrp(void) { return 1; }
static inline pid_t tcgetpgrp(int fd) { return isatty(fd) ? 1 : 0; }
static inline pid_t fork(void) { return -1; }
static inline int kill(pid_t pid, int signal) { (void)pid, (void)signal; return -1; }
static inline int daemon(int directory, int files) { (void)directory, (void)files; return -1; }
int dup2(int from, int to);
int execvp(const char *name, char *const *args);
pid_t waitpid(pid_t pid, int *result, int options);
#define WIFEXITED(status)   1
#define WEXITSTATUS(status) (status)
// Like setjmp() it returns twice, first in the new process
extern jmp_buf process_start;
int process_fork(void);
int process_id(void);
#define vfork() (setjmp(process_start) ? process_id() : process_fork())
static inline int execv(const char *name, char *const *args) { (void)name, (void)args; return -1; }

enum { LOG_ERR = 3, LOG_WARNING, LOG_NOTICE, LOG_INFO, LOG_DEBUG, LOG_AUTH = 32 };

// ---- Random numbers ----

#define GRND_NONBLOCK 1
ssize_t getrandom(void *data, size_t size, unsigned flags);

// ---- scp ----

#ifdef DBMULTI_scp
#include "scp.h"
#else

// ---- Rights of files ----

// The server wants to know who could change authorized_keys. Nothing here has an owner. If
// a file is missing, that shows when it is opened
#include <sys/stat.h>
#define S_IWGRP 0020
#define S_IWOTH 0002
#define st_uid  st_size * 0
static inline int unix_stat(const char *path, struct stat *s)
{
    (void)path;
    memset(s, 0, sizeof *s);
    return 0;
}
#define stat(path, s) unix_stat(path, s)
#endif
