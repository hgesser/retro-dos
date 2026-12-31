// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// unix.c: the part of Unix that Dropbear needs: sockets, select(), a terminal, and the
// directory ~/.ssh

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <libintl.h>
#include <netname.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bdos.h"
#include "devices.h"
#include "keys.h"
#include "process.h"
#include "terminal.h"
#include "unix.h"

// ---- Errors ----

char *__real_strerror(int error);

char *__wrap_strerror(int error)
{
    if (error <= NET_ERRNO) return __real_strerror(error);
    int e = NET_ERRNO - error;
    switch (e) {
        case ERR_NO_ANSWER: return _("the server does not answer");
        case ERR_REFUSED:   return _("the server refuses the connection");
        case ERR_BROKEN:    return _("the connection was interrupted");
        default:            return (char *)net_message(e);
    }
}

// ---- Sockets ----

// The numbers of files are smaller
#define FIRST_SOCKET 64
#define SOCKETS      8
#define CONNECT_TIMEOUT 10000000        // microseconds

static struct { int used, tcp, error, connected; uint64_t start; } sockets[SOCKETS];

static int is_socket(int fd)
{
    return fd >= FIRST_SOCKET && fd < FIRST_SOCKET + SOCKETS && sockets[fd - FIRST_SOCKET].used;
}

int socket(int family, int type, int protocol)
{
    (void)type, (void)protocol;
    for (int i = 0; i < SOCKETS && family == AF_INET; i++)
        if (!sockets[i].used) {
            sockets[i].used = 1;
            sockets[i].tcp = -1;
            sockets[i].error = sockets[i].connected = 0;
            return FIRST_SOCKET + i;
        }
    errno = EMFILE;
    return -1;
}

int socket_accepted(int tcp)
{
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockets[fd - FIRST_SOCKET].tcp = tcp;
    sockets[fd - FIRST_SOCKET].connected = 1;
    return fd;
}

int connect(int fd, const struct sockaddr *address, socklen_t size)
{
    (void)size;
    const struct sockaddr_in *a = (const struct sockaddr_in *)address;
    if (!is_socket(fd)) {
        errno = EBADF;
        return -1;
    }
    struct tcp_connect to = { .port = ntohs(a->sin_port) };
    memcpy(to.ip, &a->sin_addr, 4);
    int r = (int)bdos_call(0x112, (uint64_t)&to);
    sockets[fd - FIRST_SOCKET].tcp = r;
    sockets[fd - FIRST_SOCKET].start = net_micros();
    errno = r < 0 ? NET_ERRNO - r : EINPROGRESS;
    return -1;
}

// What has happened to a connection? Remembers an error
static struct tcp_info look(int fd)
{
    int i = fd - FIRST_SOCKET;
    struct tcp_info t = { .socket = sockets[i].tcp };
    int r = (int)bdos_call(0x119, (uint64_t)&t);
    if (r < 0) t.error = r;
    if (t.connected) sockets[i].connected = 1;
    if (!sockets[i].connected && !t.error && net_micros() - sockets[i].start > CONNECT_TIMEOUT)
        t.error = ERR_NO_ANSWER;
    if (t.error) sockets[i].error = t.error;
    return t;
}

int getpeername(int fd, struct sockaddr *address, socklen_t *size)
{
    struct sockaddr_in *a = (struct sockaddr_in *)address;
    if (!is_socket(fd)) return -1;
    struct tcp_info t = look(fd);
    a->sin_family = AF_INET;
    a->sin_port = htons(t.port);
    memcpy(&a->sin_addr, t.ip, 4);
    *size = sizeof *a;
    return 0;
}

int getsockopt(int fd, int level, int name, void *value, socklen_t *size)
{
    (void)level, (void)size;
    if (!is_socket(fd) || name != SO_ERROR) return -1;
    look(fd);
    int error = sockets[fd - FIRST_SOCKET].error;
    *(int *)value = error ? NET_ERRNO - error : 0;
    return 0;
}

static ssize_t socket_read(int fd, void *data, size_t size)
{
    struct tcp_info t = look(fd);
    if (t.received == 0) {
        if (t.error) errno = NET_ERRNO - t.error;
        else if (t.finished) return 0;
        else errno = EAGAIN;
        return -1;
    }
    struct tcp_data d = { .socket = t.socket, .size = size, .data = data };
    int r = (int)bdos_call(0x114, (uint64_t)&d);
    if (r == 0) return d.size;
    errno = NET_ERRNO - r;
    return -1;
}

static ssize_t socket_write(int fd, const void *data, size_t size)
{
    struct tcp_info t = look(fd);
    if (t.error || t.room == 0) {
        errno = t.error ? NET_ERRNO - t.error : EAGAIN;
        return -1;
    }
    if (size > t.room) size = t.room;
    struct tcp_data d = { .socket = t.socket, .size = size, .data = (void *)data };
    int r = (int)bdos_call(0x113, (uint64_t)&d);
    if (r == 0) return size;
    errno = NET_ERRNO - r;
    return -1;
}

// ---- Names ----

int getaddrinfo(const char *host, const char *port, const struct addrinfo *hints,
                struct addrinfo **result)
{
    (void)hints;
    uint8_t ip[NET_ADDRESSES][4];
    *result = 0;
    char *end;
    unsigned long number = strtoul(port, &end, 10);
    if (*end || number == 0 || number > 65535) return ERR_INVALID;
    int n = net_lookup(host, ip, NET_ADDRESSES, 0);
    if (n <= 0) return n < 0 ? n : ERR_NOT_FOUND;

    for (struct addrinfo **a = result; n > 0; n--) {
        // From the last to the first
        struct { struct addrinfo info; struct sockaddr_in address; } *new = calloc(1, sizeof *new);
        if (!new) break;
        new->address.sin_family = AF_INET;
        new->address.sin_port = htons(number);
        memcpy(&new->address.sin_addr, ip[n - 1], 4);
        new->info.ai_family = AF_INET;
        new->info.ai_socktype = SOCK_STREAM;
        new->info.ai_protocol = IPPROTO_TCP;
        new->info.ai_addrlen = sizeof new->address;
        new->info.ai_addr = (struct sockaddr *)&new->address;
        new->info.ai_next = *a;
        *a = &new->info;
    }
    return *result ? 0 : ERR_MEMORY;
}

void freeaddrinfo(struct addrinfo *a)
{
    while (a) {
        struct addrinfo *next = a->ai_next;
        free(a);
        a = next;
    }
}

const char *gai_strerror(int error)
{
    return net_message(error);
}

int getnameinfo(const struct sockaddr *address, socklen_t size, char *host, socklen_t room,
                char *port, socklen_t port_room, int flags)
{
    (void)size, (void)flags;
    const struct sockaddr_in *a = (const struct sockaddr_in *)address;
    char ip[16];
    if (host) snprintf(host, room, "%s", net_format_ip(ip, (const uint8_t *)&a->sin_addr));
    if (port) snprintf(port, port_room, "%u", ntohs(a->sin_port));
    return 0;
}

// ---- Terminal ----

static struct termios settings = {
    .c_iflag = ICRNL | IXON | IUTF8,
    .c_oflag = OPOST | ONLCR,
    .c_cflag = CS8,
    .c_lflag = ISIG | ICANON | ECHO | ECHOE | ECHOK | ECHOCTL | ECHOKE | IEXTEN,
    .c_cc = { [VINTR] = 3, [VQUIT] = 28, [VERASE] = 0x7F, [VKILL] = 21, [VEOF] = 4,
              [VSTART] = 17, [VSTOP] = 19, [VSUSP] = 26, [VREPRINT] = 18, [VDISCARD] = 15,
              [VWERASE] = 23, [VLNEXT] = 22, [VMIN] = 1 },
};
static int terminal;                    // the other side draws on our screen
static uint64_t shown;                  // when

int tcgetattr(int fd, struct termios *t)
{
    (void)fd;
    *t = settings;
    return 0;
}

static void show(void)
{
    terminal_show();
    shown = net_micros();
}

static void leave_terminal(void)
{
    if (terminal) terminal_end();
    terminal = 0;
}

// Dropbear switches to single keys when the other side is ready for them
int tcsetattr(int fd, int when, const struct termios *t)
{
    (void)fd, (void)when;
    int on = !(t->c_lflag & ICANON) && isatty(1);
    settings = *t;
    if (on && !terminal) {
        static int once;
        if (!once++) atexit(leave_terminal);
        fflush(stdout);
        bdos_call(0x33, BREAK_HANDLE);  // the other side gets Ctrl-C
        terminal = 1;
        terminal_start();
        show();
    } else if (!on) {
        leave_terminal();
    }
    return 0;
}

int ioctl(int fd, int what, ...)
{
    (void)fd;
    va_list args;
    va_start(args, what);
    struct winsize *w = va_arg(args, struct winsize *);
    va_end(args);
    *w = (struct winsize){ .ws_row = 30, .ws_col = 80 };
    return 0;
}

char *getpass(const char *prompt)
{
    static char password[512];
    size_t n = 0;
    // Also if the input comes from a file or a pipe
    int64_t old = -1;
    if (!isatty(0)) old = bdos_call2(0x46, HANDLE_IN, HANDLE_IN);
    fprintf(stderr, "%s", prompt);
    fflush(stderr);
    for (;;) {
        char key[KEY_ROOM];
        size_t k = keys_raw(key, 0);
        if (key[0] == '\r' || key[0] == '\n') break;
        if (key[0] == '\b' || key[0] == 0x7F) {
            if (n > 0) do n--; while (n > 0 && (password[n] & 0xC0) == 0x80);
        } else if (key[0] == 3) {
            password[n++] = 3;          // cancelled
            break;
        } else if ((uint8_t)key[0] >= ' ' && n + k < sizeof password - 1) {
            memcpy(password + n, key, k);
            n += k;
        }
    }
    password[n] = 0;
    if (old >= 0) bdos_call2(0x46, old, HANDLE_IN);
    fprintf(stderr, "\n");
    return password;
}

// Text of the other side without a terminal
static ssize_t write_text(int fd, const char *data, size_t size)
{
    static uint32_t state[2];
    char text[256], out[2 * sizeof text];
    fflush(stdout);
    for (size_t done = 0; done < size; done += sizeof text) {
        size_t part = size - done < sizeof text ? size - done : sizeof text, n = 0;
        part = terminal_convert(text, data + done, part, &state[fd - 1]);
        for (size_t i = 0; i < part; i++) {
            if (text[i] == '\n') out[n++] = '\r';
            out[n++] = text[i];
        }
        bdos_call3(0x40, fd, (uint64_t)out, n);
    }
    return size;
}

// ---- Files and sockets ----

const struct special_file *special_file;

static int is_special(int fd)
{
    return special_file && fd >= special_file->first
           && fd < special_file->first + special_file->count;
}

ssize_t __real_read(int fd, void *data, size_t size);
ssize_t __real_write(int fd, const void *data, size_t size);
int     __real_close(int fd);

int     __real_isatty(int fd);

int __wrap_isatty(int fd)
{
    fd = process_file(fd);
    return fd < FIRST_SOCKET && __real_isatty(fd);
}

ssize_t __wrap_read(int fd, void *data, size_t size)
{
    fd = process_file(fd);
    if (is_pipe(fd)) return pipe_read(fd, data, size);
    if (is_socket(fd)) return socket_read(fd, data, size);
    if (is_special(fd)) return special_file->read(fd, data, size);
    if (fd >= FIRST_SOCKET) {
        errno = EAGAIN;
        return -1;
    }
    if (fd != 0 || !isatty(0)) return __real_read(fd, data, size);
    if (!terminal) return keys_take(data, size);
    if (terminal_has_answer()) return terminal_answer(data, size);

    size_t n = 0;                       // everything that is waiting
    while (n + KEY_ROOM <= size && keys_waiting())
        n += keys_raw((char *)data + n, terminal_cursor_keys());
    return n;
}

ssize_t __wrap_write(int fd, const void *data, size_t size)
{
    fd = process_file(fd);
    if (is_pipe(fd)) return pipe_write(fd, data, size);
    if (is_socket(fd)) return socket_write(fd, data, size);
    if (is_special(fd)) return special_file->write(fd, data, size);
    if (fd >= FIRST_SOCKET) return size;
    if ((fd != 1 && fd != 2) || !isatty(fd)) return __real_write(fd, data, size);
    if (!terminal) return write_text(fd, data, size);
    terminal_write(data, size);
    return size;
}

int __wrap_close(int fd)
{
    if (process_close(fd)) return 0;
    if (is_pipe(fd)) return pipe_close(fd);
    if (is_special(fd)) return special_file->close(fd);
    if (is_socket(fd)) {
        int i = fd - FIRST_SOCKET;
        if (sockets[i].tcp >= 0) bdos_call(0x115, sockets[i].tcp);
        sockets[i].used = 0;
        return 0;
    }
    // DOS does not like a program that closes these
    if (fd <= 2 || fd >= FIRST_SOCKET) return 0;
    return __real_close(fd);
}

int dup(int fd)
{
    (void)fd;
    return NO_FILE;                     // only for fcntl()
}

// ---- Waiting ----

static int input_ready(void)
{
    if (!isatty(0)) return 1;
    if (!terminal) return keys_line();
    return terminal_has_answer() || keys_waiting();
}

static void pause_program(void)
{
    uint64_t start = net_micros();
    keys_waiting();                     // ends the program if it shall stop
    while (net_micros() - start < 1000) asm volatile("yield");
}

int select(int count, fd_set *in, fd_set *out, fd_set *error, struct timeval *timeout)
{
    (void)error;
    uint64_t start = net_micros(), wait = 0;
    if (timeout) wait = (uint64_t)timeout->tv_sec * 1000000 + timeout->tv_usec;
    fd_set want_in, want_out;
    FD_ZERO(&want_in);
    FD_ZERO(&want_out);
    if (in)  want_in  = *in;
    if (out) want_out = *out;

    for (;;) {
        int ready = 0;
        if (in)  FD_ZERO(in);
        if (out) FD_ZERO(out);
        // Also calls the network, and ends the program with Ctrl-C if there is no terminal
        int keys = __real_isatty(0) && keys_waiting();
        for (int fd = 0; fd < count; fd++) {
            int r = FD_ISSET(fd, &want_in), w = FD_ISSET(fd, &want_out);
            if (!r && !w) continue;
            int file = process_file(fd);
            if (is_pipe(file)) {
                r = r && pipe_ready(file, 0);
                w = w && pipe_ready(file, 1);
            } else if (is_socket(fd)) {
                struct tcp_info t = look(fd);
                r = r && (t.received || t.finished || t.error);
                w = w && ((t.connected && t.room) || t.error);
            } else if (is_special(fd)) {
                r = r && special_file->ready(fd, 0);
                w = w && special_file->ready(fd, 1);
            } else if (fd == 0) {
                r = r && (keys || !isatty(0) || terminal_has_answer()) && input_ready();
            } else if (file >= FIRST_SOCKET) {
                r = w = 0;
            }
            if (r) FD_SET(fd, in);
            if (w) FD_SET(fd, out);
            ready += r + w;
        }
        // While much arrives, 30 times per second is enough
        if (terminal && terminal_changed() && (!ready || net_micros() - shown > 33333)) show();
        if (ready) return ready;
        if (timeout && net_micros() - start >= wait) return 0;
        process_wait();
        if (special_file) pause_program();
    }
}

// ---- Time ----

int gettimeofday(struct timeval *t, void *zone)
{
    (void)zone;
    struct timespec now;
    timespec_get(&now, TIME_UTC);
    t->tv_sec = now.tv_sec;
    t->tv_usec = now.tv_nsec / 1000;
    return 0;
}

int clock_gettime(int clock, struct timespec *t)
{
    (void)clock;
    uint64_t us = net_micros();
    t->tv_sec = us / 1000000;
    t->tv_nsec = us % 1000000 * 1000;
    return 0;
}

int nanosleep(const struct timespec *t, struct timespec *rest)
{
    (void)rest;
    uint64_t start = net_micros(), wait = t->tv_sec * 1000000UL + t->tv_nsec / 1000;
    while (net_micros() - start < wait) process_wait();
    return 0;
}

// ---- Random numbers ----

// Only real ones. Without them there must not be any encryption
ssize_t getrandom(void *data, size_t size, unsigned flags)
{
    (void)flags;
    if (bdos_call2(0x116, (uint64_t)data, size) != 0) {
        fprintf(stderr, "%s%s\n", special_file ? "" : "ssh: ",
                _("no encryption without random numbers from the hardware"));
        exit(1);
    }
    return size;
}

// ---- Large numbers ----

// The compiler calls this to divide 128 bits, normally it is in its own library
unsigned __int128 __udivti3(unsigned __int128 a, unsigned __int128 b);
unsigned __int128 __udivti3(unsigned __int128 a, unsigned __int128 b)
{
    if (a >> 64 == 0) return b >> 64 ? 0 : (uint64_t)a / (uint64_t)b;
    unsigned __int128 result = 0, rest = 0;
    for (int bit = 127; bit >= 0; bit--) {
        rest = rest << 1 | (a >> bit & 1);
        result <<= 1;
        if (rest >= b) {
            rest -= b;
            result |= 1;
        }
    }
    return result;
}

// ---- User and directory ----

char *__real_getenv(const char *name);
FILE *__real_fopen(const char *name, const char *mode);
int   __real_mkdir(const char *path);
int   __real_open(const char *name, int flags, ...);
int   __real_access(const char *name, int mode);

// With HOME the files are there in .ssh as on Linux, otherwise in SSH_DIR
#define SSH_DIR NET_CONFIG "ssh"

static const char *find_path(char *buf, size_t size, const char *path)
{
    if (strncmp(path, "~/.ssh", 6) != 0) return path;
    snprintf(buf, size, "%s%s", SSH_DIR, path + 6);
    return buf;
}

const char *unix_path(const char *path)
{
    static char buf[FILENAME_MAX];
    return find_path(buf, sizeof buf, path);
}

char *__wrap_getenv(const char *name)
{
    char *value = __real_getenv(name);
    if (value) return value;
    if (strcmp(name, "HOME") == 0) return "~";
    if (strcmp(name, "TERM") == 0) return "linux";
    return 0;
}

FILE *__wrap_fopen(const char *name, const char *mode)
{
    char buf[FILENAME_MAX];
    if (strcmp(name, "/dev/tty") == 0) name = "con";
    else if (strncmp(name, "/dev/", 5) == 0) return 0;
    return __real_fopen(find_path(buf, sizeof buf, name), mode);
}

int __wrap_open(const char *name, int flags, ...)
{
    char buf[FILENAME_MAX];
    if (strcmp(name, "/dev/null") == 0) name = "nul";
    return __real_open(find_path(buf, sizeof buf, name), flags);
}

int __wrap_access(const char *name, int mode)
{
    char buf[FILENAME_MAX];
    return __real_access(find_path(buf, sizeof buf, name), mode);
}

int __wrap_mkdir(const char *path)
{
    char buf[FILENAME_MAX];
    return __real_mkdir(find_path(buf, sizeof buf, path));
}

struct passwd *getpwnam(const char *name)
{
    static struct passwd p;
    static char copy[256];
    snprintf(copy, sizeof copy, "%s", name);
    p.pw_name = copy;
    p.pw_dir = getenv("HOME");
    p.pw_passwd = p.pw_shell = "";
    return &p;
}

char *getusershell(void)
{
    return "/bin/sh";                   // what Dropbear expects
}

struct passwd *getpwuid(uid_t uid)
{
    static struct passwd p;
    (void)uid;
    p.pw_name = getenv("USER");
    if (!p.pw_name) p.pw_name = "root";     // tools/ssh/main.c asks for a name before
    p.pw_dir = getenv("HOME");
    p.pw_passwd = p.pw_shell = "";
    return &p;
}
