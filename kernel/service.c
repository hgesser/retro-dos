// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// service.c: programs that start on core 1 when somebody connects to their port
//
// The kernel listens on the port of each service. When somebody connects, core 1 starts
// the program. It calls listen as always, and then gets our socket with everybody who is
// waiting there. When it ends we listen again. Core 1 has only one program at a time,
// so visitors of the other services have to wait, see SERVICE_PATIENCE in net.h

#include "bios.h"
#include "core.h"
#include "log.h"
#include "net.h"
#include "path.h"
#include "service.h"
#include "timer.h"

#define SERVICES 8

static struct entry {
    int      used;
    int      leaving;               // remove it when the program has ended
    uint32_t port;
    int      socket;
    uint32_t starts;
    int      error;                 // the program could not start the last time
    int64_t  code;                  // its exit code
} entries[SERVICES];

// This is a lot, so it is not behind the kernel. Nobody clears it at the start
static struct text {
    char program[PATH_SIZE], args[SERVICE_ARGS];
    char directory[PATH_SIZE];      // may disappear until the program starts
    char env[ENV_SIZE];
} texts[SERVICES] __attribute__((aligned(8), section(".bss.network")));

static struct entry *running;       // its program is on core 1

static struct entry *find(uint32_t port)
{
    for (struct entry *e = entries; e < entries + SERVICES; e++)
        if (e->used && e->port == port) return e;
    return 0;
}

static struct text *text_of(const struct entry *e)
{
    return &texts[e - entries];
}

static void start_message(int level, const struct entry *e)
{
    log_start(level, "service");
    print("port ");
    print_decimal(e->port);
    print(", ");
}

// ---- For programs ----

int service_add(const struct service *new)
{
    struct core_info core;
    if (core_info(1, &core) != 0) return ERR_DEVICE;
    if (new->port < 1 || new->port > 0xFFFF) return ERR_INVALID;
    if (find(new->port)) return ERR_EXISTS;
    struct entry *e = entries;
    while (e < entries + SERVICES && e->used) e++;
    if (e == entries + SERVICES) return ERR_TOO_MANY;

    struct text *t = text_of(e);
    struct location l;
    struct fat_entry f;
    int error = path_find(new->program, &l, &f);
    if (!error) error = path_full(new->program, t->program);
    if (!error) error = copy_text(t->args, new->args ? new->args : "", SERVICE_ARGS);
    if (error) return error;
    copy_environment(t->env, exec_environment());
    int drive = get_current_drive();
    __builtin_memcpy(t->directory, "A:\\", 4);
    t->directory[0] += drive;
    char current[PATH_SIZE];
    error = path_current(drive, current);
    if (!error) error = copy_text(t->directory + 3, current, PATH_SIZE - 3);
    if (error) return ERR_PATH;

    int socket = net_service_open(new->port);
    if (socket < 0) return socket;
    *e = (struct entry){ .used = 1, .port = new->port, .socket = socket };
    core_wake();
    return 0;
}

static void forget(struct entry *e)
{
    net_service_close(e->socket);
    e->used = 0;
}

int service_remove(uint32_t port)
{
    struct entry *e = find(port);
    if (!e) return ERR_NOT_FOUND;
    if (e != running) {
        forget(e);
        return 0;
    }
    e->leaving = 1;
    core_stop(1);
    if (core_number() != 0) return 0;   // the program removes itself
    uint64_t start = micros();
    while (e == running && e->leaving) {
        if (micros() - start > 3000000) return ERR_ACCESS;
        keep_waiting();
    }
    return 0;
}

int service_get(uint32_t n, struct service_info *info)
{
    // In the order of the ports
    const struct entry *e = 0;
    for (uint32_t last = 0; ; last = e->port) {
        e = 0;
        for (const struct entry *x = entries; x < entries + SERVICES; x++)
            if (x->used && x->port > last && (!e || x->port < e->port)) e = x;
        if (!e) return ERR_NOT_FOUND;
        if (n-- == 0) break;
    }
    const struct text *t = text_of(e);
    *info = (struct service_info){ .port = e->port, .starts = e->starts,
                                   .error = e->error, .code = e->code };
    info->state = e != running ? SERVICE_WAITS
                  : e->leaving ? SERVICE_ENDS : SERVICE_RUNS;
    copy_text(info->program, t->program, sizeof info->program);
    copy_text(info->args,    t->args,    sizeof info->args);
    net_service_visitors(e->socket, info);
    return 0;
}

int service_port(void)
{
    return core_number() != 0 && running ? (int)running->port : 0;
}

// ---- For core 1 ----

int services_wanted(void)
{
    for (int i = 0; i < SERVICES; i++)
        if (entries[i].used) return 1;
    return 0;
}

static int go_to(const char *directory)
{
    path_reset();
    int error = path_change(directory);
    return error ? error : set_current_drive(directory[0] - 'A');
}

int service_next(struct service_start *start)
{
    struct tcp_info visitor;
    int socket = net_service_next(&visitor);
    if (socket < 0) return 0;
    struct entry *e = entries;
    while (!e->used || e->socket != socket) e++;
    struct text *t = text_of(e);

    running = e;
    e->starts++;
    log_only_buffer(1);
    start_message(LOG_NOTICE, e);
    for (int i = 0; i < 4; i++) {
        if (i) print(".");
        print_decimal(visitor.ip[i]);
    }
    print(": ");
    print(t->program);
    log_end();
    log_only_buffer(0);
    if (go_to(t->directory) != 0) {
        path_reset();
        service_ended(ERR_PATH, 0);
        return 0;
    }
    *start = (struct service_start){ t->program, t->args, t->env };
    return 1;
}

void service_ended(int error, int64_t code)
{
    struct entry *e = running;
    if (!e) return;
    running = 0;
    e->error = error;
    e->code  = code;
    if (error) {
        start_message(LOG_WARN, e);
        print(error == ERR_PATH ? "cannot find " : "cannot start ");
        print(error == ERR_PATH ? text_of(e)->directory : text_of(e)->program);
        log_end();
    }
    if (e->leaving) {
        forget(e);
    } else if (!net_service_served(e->socket)) {
        // Otherwise it would start again and again for the same visitor
        start_message(LOG_WARN, e);
        print("the program has not answered");
        log_end();
        net_service_refuse(e->socket);
    }
}
