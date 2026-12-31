// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// process.c: scp starts ssh as a second program and talks to it through pipes, see
// process.h

#include <errno.h>
#include <io.h>
#include <netname.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include "localoptions.h"
#include "process.h"
#include "unix.h"

[[noreturn]] void __real_exit(int code);
[[noreturn]] void __real__exit(int code);
[[noreturn]] void __wrap_exit(int code);
[[noreturn]] void __wrap__exit(int code);
int cli_main(int argc, char **argv);    // in ../src/cli-main.c

// ---- The two of them ----

#define SCP 0
#define SSH 1
#define STACK_SIZE 0x30000
#define SSH_ID     2                    // number of the process
#define MAX_ARGS   32

static jmp_buf places[2];               // where the one that waits continues
static int     running = SCP;
static int     alive;                   // ssh has been started and not ended yet
static int     status;                  // what it returned
static int     files[2] = { -1, -1 };   // its 0 and 1
static char   *arguments[MAX_ARGS + 1];

static int  child;                      // between vfork() and execvp()
jmp_buf     process_start;              // where vfork() was called

static void change(int to)
{
    int from = running;
    if (setjmp(places[from]) != 0) return;
    running = to;
    longjmp(places[to], 1);
}

int process_file(int fd)
{
    return running == SSH && (fd == 0 || fd == 1) && files[fd] >= 0 ? files[fd] : fd;
}

int process_close(int fd)
{
    if (child) return 1;                // scp still needs its side
    if (running != SSH || fd < 0 || fd > 1 || files[fd] < 0) return 0;
    if (files[fd] != NO_FILE) pipe_close(files[fd]);
    files[fd] = NO_FILE;
    return 1;
}

void process_wait(void)
{
    if (running == SSH) change(SCP);
}

// ---- Time signal ----

// scp shows every second how far it is
static void (*alarm_handler)(int);
static uint64_t alarm_time;             // 0 = none

void (*signal(int number, void (*handler)(int)))(int)
{
    if (number == SIGALRM) alarm_handler = handler;
    return SIG_DFL;
}

unsigned alarm(unsigned seconds)
{
    alarm_time = seconds ? net_micros() + seconds * 1000000UL : 0;
    return 0;
}

static void check_alarm(void)
{
    if (alarm_time == 0 || running != SCP || net_micros() < alarm_time) return;
    alarm_time = 0;
    if (alarm_handler) alarm_handler(SIGALRM);
}

// ---- Pipes ----

#define PIPES     8
#define PIPE_SIZE 0x8000

// Even numbers are for reading, odd ones for writing
static struct {
    int users[2];                       // of both ends
    char *data;
    size_t start, count;
} pipes[PIPES];

int is_pipe(int fd)
{
    return fd >= FIRST_PIPE && fd < FIRST_PIPE + 2 * PIPES
           && pipes[(fd - FIRST_PIPE) / 2].users[fd % 2] > 0;
}

int pipe(int fds[2])
{
    for (int i = 0; i < PIPES; i++) {
        if (pipes[i].users[0] || pipes[i].users[1]) continue;
        if (!pipes[i].data) pipes[i].data = malloc(PIPE_SIZE);
        if (!pipes[i].data) break;
        pipes[i].users[0] = pipes[i].users[1] = 1;
        pipes[i].start = pipes[i].count = 0;
        fds[0] = FIRST_PIPE + 2 * i;
        fds[1] = FIRST_PIPE + 2 * i + 1;
        return 0;
    }
    errno = EMFILE;
    return -1;
}

int pipe_close(int fd)
{
    pipes[(fd - FIRST_PIPE) / 2].users[fd % 2]--;
    return 0;
}

ssize_t pipe_read(int fd, void *data, size_t size)
{
    int i = (fd - FIRST_PIPE) / 2;
    check_alarm();
    while (pipes[i].count == 0) {
        if (pipes[i].users[1] == 0) return 0;
        if (running == SSH || !alive) {
            errno = EAGAIN;
            return running == SSH ? -1 : 0;
        }
        change(SSH);
        check_alarm();
    }
    // Up to the end of the buffer, the rest comes with the next call
    size_t n = PIPE_SIZE - pipes[i].start;
    if (n > pipes[i].count) n = pipes[i].count;
    if (n > size) n = size;
    memcpy(data, pipes[i].data + pipes[i].start, n);
    pipes[i].start = (pipes[i].start + n) % PIPE_SIZE;
    pipes[i].count -= n;
    return n;
}

ssize_t pipe_write(int fd, const void *data, size_t size)
{
    int i = (fd - FIRST_PIPE) / 2;
    check_alarm();
    while (pipes[i].count == PIPE_SIZE && pipes[i].users[0] > 0) {
        if (running == SSH) {
            errno = EAGAIN;
            return -1;
        }
        if (!alive) break;
        change(SSH);
        check_alarm();
    }
    if (pipes[i].users[0] == 0 || pipes[i].count == PIPE_SIZE) {
        errno = EPIPE;
        return -1;
    }
    size_t end = (pipes[i].start + pipes[i].count) % PIPE_SIZE;
    size_t n = PIPE_SIZE - pipes[i].count;
    if (n > PIPE_SIZE - end) n = PIPE_SIZE - end;
    if (n > size) n = size;
    memcpy(pipes[i].data + end, data, n);
    pipes[i].count += n;
    return n;
}

int pipe_ready(int fd, int write)
{
    int i = (fd - FIRST_PIPE) / 2;
    if (pipes[i].users[!write] == 0) return 1;      // read() or write() tells it
    return write ? pipes[i].count < PIPE_SIZE : pipes[i].count > 0;
}

// ---- Start and end of ssh ----

int process_fork(void)
{
    if (alive) {
        errno = EAGAIN;
        return -1;
    }
    child = 1;
    files[0] = files[1] = -1;
    return 0;
}

int process_id(void)
{
    return SSH_ID;
}

int dup2(int from, int to)
{
    if (!child || to < 0 || to > 1 || !is_pipe(from)) {
        errno = EBADF;
        return -1;
    }
    files[to] = from;
    pipes[(from - FIRST_PIPE) / 2].users[from % 2]++;
    return to;
}

static void end_ssh(int code)
{
    for (int i = 0; i < 2; i++)
        if (files[i] >= 0 && files[i] != NO_FILE) pipe_close(files[i]);
    files[0] = files[1] = -1;
    status = code & 0xFF;
    alive = 0;
}

static void run_ssh(void)
{
    int argc = 0;
    while (arguments[argc]) argc++;
    __wrap_exit(cli_main(argc, arguments));
}

int execvp(const char *file, char *const *args)
{
    static char *stack;
    int n = 0;
    if (!child || strcmp(file, DROPBEAR_PATH_SSH_PROGRAM) != 0) {
        errno = ENOENT;
        return -1;
    }
    if (!stack) stack = malloc(STACK_SIZE);
    if (!stack) {
        errno = ENOMEM;
        return -1;
    }
    // scp releases its own ones
    for (; args[n] && n < MAX_ARGS; n++) arguments[n] = strdup(args[n]);
    arguments[n] = 0;
    // The first change() goes to run_ssh() with the new stack
    memset(places[SSH], 0, sizeof places[SSH]);
    places[SSH][11] = (uint64_t)run_ssh;
    places[SSH][12] = ((uint64_t)stack + STACK_SIZE) & ~15UL;
    child = 0;
    alive = 1;
    longjmp(process_start, 1);
}

pid_t waitpid(pid_t pid, int *result, int options)
{
    (void)options;
    if (pid != SSH_ID) {
        errno = ESRCH;
        return -1;
    }
    while (alive) {
        change(SSH);
        check_alarm();
    }
    if (result) *result = status;
    return pid;
}

void __wrap_exit(int code)
{
    if (running != SSH) __real_exit(code);
    end_ssh(code);
    running = SCP;
    longjmp(places[SCP], 1);
}

void __wrap__exit(int code)
{
    if (!child) __real__exit(code);
    end_ssh(code);                      // execvp() did not work
    child = 0;
    longjmp(process_start, 1);
}
