// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// core.c: the second core of the processor and the lock of the kernel
//
// Core 0 does everything that has to do with keyboard and screen, as if it was alone.
// Core 1 sleeps until it gets a program. That has no screen and no keyboard, but
// otherwise all functions of the BDOS

#include "bios.h"
#include "core.h"
#include "log.h"
#include "path.h"
#include "timer.h"

// ---- The lock ----

// As with numbered tickets in a waiting room: everybody gets a turn
static struct {
    uint32_t next, serving;
} __attribute__((aligned(64))) lock;

void kernel_lock(void)
{
    uint32_t mine, new, failed;
    do asm volatile("ldaxr %w0, [%3]     \n"
                    "add   %w1, %w0, #1  \n"
                    "stxr  %w2, %w1, [%3]"
                    : "=&r"(mine), "=&r"(new), "=&r"(failed) : "r"(&lock.next)
                    : "memory");
    while (failed);
    while (__atomic_load_n(&lock.serving, __ATOMIC_ACQUIRE) != mine)
        asm volatile("yield");
}

void kernel_unlock(void)
{
    __atomic_store_n(&lock.serving, lock.serving + 1, __ATOMIC_RELEASE);
}

// ---- Core 1 ----

// start.S reads this without a cache, so it has to be in memory
struct core_start {
    uint64_t mair, tcr, ttbr;
    uint64_t ready;
} __attribute__((aligned(64))) core_start;

// start.S knows the size. There is no room for it behind the kernel
uint8_t core_stack[0x20000] __attribute__((aligned(16), section(".bss.network")));

#define ARGS_SIZE 512

static struct {
    int  running;               // the core has reported
    int  wanted;                // there is a program for it
    int  stop;
    int64_t code;               // of the last one, or ERR_...
    char name[PATH_SIZE], args[ARGS_SIZE], env[ENV_SIZE];
    char line[200];             // of its output
    unsigned length;
} core;                         // so far there is only core 1

void core_prepare(uint64_t mair, uint64_t tcr, uint64_t ttbr)
{
    core_start.mair = mair;
    core_start.tcr  = tcr;
    core_start.ttbr = ttbr;
    asm volatile("dsb sy");
    core_start.ready = 1;
    asm volatile("dc civac, %0; dsb sy; sev" : : "r"(&core_start) : "memory");
}

void kernel_yield(void)
{
    kernel_unlock();
    kernel_lock();
}

// Core 1 begins here, called by start.S
void core_main(void)
{
    kernel_lock();
    core.running = 1;
    for (;;) {
        while (!core.wanted) {
            kernel_unlock();
            asm volatile("wfe");        // until core_run(), or by chance
            kernel_lock();
        }
        int error = exec(core.name, core.args, core.env);
        core.code = error ? error : (int64_t)exec_code();
        if (core.length) core_print("\n", 1);
        core.wanted = 0;
    }
}

void cores_start(void)
{
    int error = bios.start_core(1);
    uint64_t start = micros();
    while (!error && !core.running && micros() - start < 100000) kernel_yield();
    if (core.running) {
        log_text(LOG_NOTICE, "core", "core 1 is running");
        return;
    }
    log_start(LOG_WARN, "core");
    print("core 1 does not start, error ");
    print_hex(error);
    log_end();
}

static int copy(char *to, const char *from, unsigned size)
{
    unsigned n = 0;
    while (from[n] && n < size - 1) {
        to[n] = from[n];
        n++;
    }
    to[n] = 0;
    return from[n] ? ERR_INVALID : 0;
}

int core_run(const char *name, const char *args, const char *env)
{
    if (!core.running) return ERR_NOT_FOUND;
    if (core.wanted) return ERR_ACCESS;
    struct location l;
    struct fat_entry f;
    int error = path_find(name, &l, &f);
    if (!error) error = path_full(name, core.name);
    if (!error) error = copy(core.args, args ? args : "", sizeof core.args);
    if (error) return error;

    if (!env) env = exec_environment();
    unsigned n = 0;
    while (env && (env[n] || (n > 0 && env[n - 1])) && n < sizeof core.env - 2) {
        core.env[n] = env[n];
        n++;
    }
    core.env[n] = core.env[n + 1] = 0;

    path_inherit(1);
    core.stop   = 0;
    core.code   = 0;
    core.wanted = 1;
    asm volatile("dsb sy; sev");
    return 0;
}

int core_info(uint32_t n, struct core_info *info)
{
    if (n != 1 || !core.running) return ERR_NOT_FOUND;
    info->running = core.wanted;
    info->code    = core.code;
    copy(info->program, core.name, sizeof info->program);
    return 0;
}

int core_stop(uint32_t n)
{
    if (n != 1 || !core.running) return ERR_NOT_FOUND;
    if (core.wanted) core.stop = 1;
    return 0;
}

int core_stopped(void)
{
    return core.stop;
}

// ---- Output ----

static void end_line(void)
{
    // Name of the program without the path and the extension
    char name[12];
    const char *s = core.name;
    for (const char *p = s; *p; p++)
        if (*p == '\\' || *p == ':') s = p + 1;
    unsigned n = 0;
    while (s[n] && s[n] != '.' && n < sizeof name - 1) {
        name[n] = s[n];
        n++;
    }
    name[n] = 0;
    core.line[core.length] = 0;
    core.length = 0;
    print_later(1);
    log_text(LOG_NOTICE, name, core.line);
    print_later(0);
}

void core_print(const char *s, uint64_t n)
{
    for (; n > 0; n--, s++) {
        if (*s == '\n') {
            end_line();
        } else if ((uint8_t)*s >= ' ') {
            if (core.length == sizeof core.line - 1) end_line();
            core.line[core.length++] = *s;
        }
    }
}
