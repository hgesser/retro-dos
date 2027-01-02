/* Retro-DOS
   SPDX-License-Identifier: GPL-2.0-or-later
   Nothing here waits for several files */
#pragma once
typedef unsigned nfds_t;
struct pollfd { int fd; short events, revents; };
#define POLLIN 1
int poll(struct pollfd *files, nfds_t count, int timeout);
