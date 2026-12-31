// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// process.h: scp starts ssh as a second program and talks to it through pipes. Here
// both are in the same program, each has its own stack. Whoever has to wait lets the
// other one work

#pragma once
#include <stddef.h>
#include <sys/types.h>

#define FIRST_PIPE 80                   // smaller numbers are files and sockets
#define NO_FILE    79                   // nothing ever arrives there

int     is_pipe(int fd);
ssize_t pipe_read(int fd, void *data, size_t size);
ssize_t pipe_write(int fd, const void *data, size_t size);
int     pipe_ready(int fd, int write);  // for select()
int     pipe_close(int fd);

// ssh started by scp has a pipe as input and output: the number behind 0 and 1
int  process_file(int fd);
int  process_close(int fd);             // of 0 and 1 in ssh, 0 = not our business
void process_wait(void);                // ssh has nothing to do
