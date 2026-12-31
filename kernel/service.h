// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// service.h: programs that start on core 1 when somebody connects to their port

#pragma once
#include "devices.h"

// Functions 126h to 128h, see devices.h
int service_add(const struct service *new);
int service_remove(uint32_t port);
int service_get(uint32_t n, struct service_info *info);
int service_port(void);

// For core.c, only on core 1. Does somebody wait for a service? Then prepare everything
// for its program and return 1
struct service_start {
    const char *name, *args, *env;
};
int  services_wanted(void);                 // is there any at all?
int  service_next(struct service_start *start);
// error = ERR_... if its program could not start, otherwise 0. code = its exit code
void service_ended(int error, int64_t code);
