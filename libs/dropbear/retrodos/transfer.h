// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// transfer.h: copy files for a visitor of the server. sftp.c does it for scp, sftp and
// others, rcp.c in the way of older ones. Both take what has arrived, do a small part of
// the work and put the answer into out, they never wait

#pragma once
#include <bdos.h>
#include <dir.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
#include <time.h>

#define TRANSFER_IN    0x18000
#define TRANSFER_OUT   0x18000
#define TRANSFER_BLOCK 0x8000               // read and write at most so much at once

struct transfer {
    int used;
    char *in, *out;                         // from start to end there is something
    size_t in_start, in_end, out_start, out_end;
    int ended;                              // nothing more arrives
    int done, status;                       // and we have finished, 0 = without errors
    int (*work)(struct transfer *t);        // 1 = it has done something
    void (*stop)(struct transfer *t);       // close everything
    void *data;                             // of sftp.c or rcp.c
};

// ---- For server.c ----

#define FIRST_TRANSFER 96                   // each has two numbers, to us and from us
#define TRANSFERS      4

int  transfer_start(const char *command);   // 0 = sftp. Returns the first number or -1
int  transfer_status(int fd);               // -1 = has not finished yet
ssize_t transfer_read(int fd, void *data, size_t size);
ssize_t transfer_write(int fd, const void *data, size_t size);
int  transfer_ready(int fd, int write);
int  transfer_close(int fd);

int sftp_start(struct transfer *t);                         // 0 = not enough memory
int rcp_start(struct transfer *t, const char *command);     // 0 = is not scp

// ---- For sftp.c and rcp.c ----

size_t transfer_room(struct transfer *t);   // makes as much as possible
void   transfer_put(struct transfer *t, const void *data, size_t size);
void   transfer_end(struct transfer *t, int status);

struct properties {
    int     directory, readonly;
    int64_t size;
    time_t  time;                           // UTC
};
int  properties_get(const char *dos, struct properties *p);     // 0 or ERR_...
void properties_from(const struct ffblk *f, struct properties *p);

// Files by their DOS names. All return ERR_... after an error
int     file_open_read(const char *dos);
int     file_open_new(const char *dos);
int     file_open_old(const char *dos);                         // to write
int     file_shut(int file);
int64_t file_get(int file, uint64_t position, void *data, size_t size);
int64_t file_put(int file, uint64_t position, const void *data, size_t size);
int     file_time(int file, time_t utc);
void    error_text(char *to, size_t size, int error);           // UTF-8
