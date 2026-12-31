// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// transfer.c: copy files for a visitor of the server, see transfer.h

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "names.h"
#include "timezone.h"
#include "transfer.h"
#include "unix.h"
#undef stat
#undef mkdir

static struct transfer transfers[TRANSFERS];

static struct transfer *find(int fd)
{
    return &transfers[(fd - FIRST_TRANSFER) / 2];
}

int transfer_start(const char *command)
{
    for (int i = 0; i < TRANSFERS; i++) {
        struct transfer *t = &transfers[i];
        if (t->used) continue;
        memset(t, 0, sizeof *t);
        t->in  = malloc(TRANSFER_IN);
        t->out = malloc(TRANSFER_OUT);
        if (t->in && t->out && (command ? rcp_start(t, command) : sftp_start(t))) {
            t->used = 2;
            return FIRST_TRANSFER + 2 * i;
        }
        free(t->in);
        free(t->out);
        return -1;
    }
    return -1;
}

int transfer_status(int fd)
{
    struct transfer *t = find(fd);
    return t->done && t->out_start == t->out_end ? t->status : -1;
}

void transfer_end(struct transfer *t, int status)
{
    if (t->done) return;
    t->done = 1;
    t->status = status;
    t->stop(t);
}

int transfer_close(int fd)
{
    struct transfer *t = find(fd);
    if (fd % 2 == 0) t->ended = 1;
    if (--t->used > 0) return 0;
    transfer_end(t, 1);                 // if somebody has left in the middle
    free(t->in);
    free(t->out);
    free(t->data);
    return 0;
}

// ---- Data ----

size_t transfer_room(struct transfer *t)
{
    if (t->out_start > 0) {
        memmove(t->out, t->out + t->out_start, t->out_end - t->out_start);
        t->out_end -= t->out_start;
        t->out_start = 0;
    }
    return TRANSFER_OUT - t->out_end;
}

void transfer_put(struct transfer *t, const void *data, size_t size)
{
    if (size > TRANSFER_OUT - t->out_end && size > transfer_room(t)) return;
    memcpy(t->out + t->out_end, data, size);
    t->out_end += size;
}

// The keys and the screen of the session want their turn, too, so only a few steps
static void work(struct transfer *t)
{
    for (int i = 0; i < 4 && !t->done && t->work(t); i++) ;
}

ssize_t transfer_read(int fd, void *data, size_t size)
{
    struct transfer *t = find(fd);
    if (t->out_start == t->out_end) work(t);
    size_t n = t->out_end - t->out_start;
    if (n == 0 && t->done) return 0;
    if (n == 0) {
        errno = EAGAIN;
        return -1;
    }
    if (n > size) n = size;
    memcpy(data, t->out + t->out_start, n);
    t->out_start += n;
    return n;
}

ssize_t transfer_write(int fd, const void *data, size_t size)
{
    struct transfer *t = find(fd);
    if (t->done) return size;
    if (TRANSFER_IN - t->in_end < size && t->in_start > 0) {
        memmove(t->in, t->in + t->in_start, t->in_end - t->in_start);
        t->in_end -= t->in_start;
        t->in_start = 0;
    }
    size_t room = TRANSFER_IN - t->in_end;
    if (size > room) size = room;
    if (size == 0) {
        errno = EAGAIN;
        return -1;
    }
    memcpy(t->in + t->in_end, data, size);
    t->in_end += size;
    return size;
}

int transfer_ready(int fd, int write)
{
    struct transfer *t = find(fd);
    if (write) return t->done || TRANSFER_IN - (t->in_end - t->in_start) > 0;
    if (t->out_start == t->out_end) work(t);
    return t->done || t->out_start != t->out_end;
}

// ---- Files ----

void properties_from(const struct ffblk *f, struct properties *p)
{
    struct tm t = {
        .tm_year = (f->ff_fdate >> 9) + 80, .tm_mon = (f->ff_fdate >> 5 & 15) - 1,
        .tm_mday = f->ff_fdate & 31,        .tm_hour = f->ff_ftime >> 11,
        .tm_min  = f->ff_ftime >> 5 & 63,   .tm_sec = (f->ff_ftime & 31) * 2,
    };
    p->directory = (f->ff_attrib & FA_DIREC) != 0;
    p->readonly  = (f->ff_attrib & FA_RDONLY) != 0;
    p->size      = p->directory ? 0 : f->ff_fsize;
    p->time      = f->ff_fdate ? timezone_to_utc(mktime(&t)) : 0;
}

int properties_get(const char *dos, struct properties *p)
{
    struct ffblk f;
    int64_t attributes = bdos_call(0x43, (uint64_t)dos);
    memset(p, 0, sizeof *p);
    if (attributes < 0) return (int)attributes;
    p->directory = (attributes & FA_DIREC) != 0;
    p->readonly  = (attributes & FA_RDONLY) != 0;
    if (dos[3] && findfirst(dos, &f, FA_DIREC | FA_HIDDEN | FA_SYSTEM) == 0)
        properties_from(&f, p);
    return 0;
}

int file_open_read(const char *dos)
{
    return (int)bdos_call2(0x3D, (uint64_t)dos, OPEN_READ);
}

int file_open_old(const char *dos)
{
    return (int)bdos_call2(0x3D, (uint64_t)dos, OPEN_BOTH);
}

int file_open_new(const char *dos)
{
    return (int)bdos_call2(0x3C, (uint64_t)dos, 0);
}

int file_shut(int file)
{
    return (int)bdos_call(0x3E, file);
}

int64_t file_get(int file, uint64_t position, void *data, size_t size)
{
    int64_t result = bdos_call3(0x42, file, position, SEEK_SET);
    if (result >= 0) result = bdos_call3(0x3F, file, (uint64_t)data, size);
    return result;
}

int64_t file_put(int file, uint64_t position, const void *data, size_t size)
{
    int64_t result = bdos_call3(0x42, file, position, SEEK_SET);
    if (result >= 0) result = bdos_call3(0x40, file, (uint64_t)data, size);
    return result >= 0 && (size_t)result < size ? ERR_FULL : result;
}

int file_time(int file, time_t utc)
{
    time_t local = timezone_to_local(utc);
    struct tm t = *localtime(&local);
    if (t.tm_year < 80 || t.tm_year > 207) return 0;    // FAT does not know it
    return (int)bdos_call3(0x57, file,
                           (t.tm_year - 80) << 9 | (t.tm_mon + 1) << 5 | t.tm_mday,
                           t.tm_hour << 11 | t.tm_min << 5 | t.tm_sec / 2);
}

int __set_errno(int64_t error);         // of the C library, from ERR_... to errno

void error_text(char *to, size_t size, int error)
{
    __set_errno(error);
    name_utf8(to, size, strerror(errno));
}
