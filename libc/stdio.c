// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// stdio.c: files with a buffer

#include <errno.h>
#include <stdint.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include "internal.h"

struct __file {
    int  used;
    int  handle;
    int  can_read, can_write;
    int  text;              // TEXT_..., see stdio.h
    char last;              // written before, for TEXT_UNIX
    int  append;
    int  eof, error;
    int  writing;           // the buffer holds unwritten data
    int  pushed;            // character from ungetc + 1, 0 = none
    int  pos, len;          // next character, number of read ones
    char buf[BUFSIZ];
};

FILE __stdin  = { .used = 1, .handle = HANDLE_IN,  .can_read  = 1, .text = 1 };
FILE __stdout = { .used = 1, .handle = HANDLE_OUT, .can_write = 1, .text = 1 };
FILE __stderr = { .used = 1, .handle = HANDLE_ERR, .can_write = 1, .text = 1 };

static FILE files[FOPEN_MAX];

static int fail(FILE *f, int64_t error)
{
    f->error = 1;
    __set_errno(error);
    return EOF;
}

static int64_t seek(FILE *f, int64_t offset, int from)
{
    return (int64_t)bdos_call3(0x42, f->handle, offset, from);
}

// ---- Writing ----

static int flush(FILE *f)
{
    int n = f->pos;
    if (!f->writing) return 0;
    f->writing = 0;
    f->pos = f->len = 0;
    if (n == 0) return 0;
    if (f->append) seek(f, 0, SEEK_END);
    int64_t done = bdos_call3(0x40, f->handle, (uint64_t)f->buf, n);
    __check_break(0);
    if (done == ERR_BROKEN) raise(SIGPIPE);
    if (done < 0) return fail(f, done);
    if (done < n) return fail(f, ERR_FULL);
    return 0;
}

// switch from reading to writing: back to the position up to which the program
// has really read
static int start_writing(FILE *f)
{
    if (f->writing) return 0;
    if (!f->can_write) return fail(f, ERR_ACCESS);
    int ahead = f->len - f->pos + (f->pushed != 0);
    if (ahead > 0) seek(f, -ahead, SEEK_CUR);
    f->pushed = f->pos = f->len = 0;
    f->eof = 0;
    f->writing = 1;
    return 0;
}

static int put_raw(FILE *f, char c)
{
    if (f->pos == BUFSIZ && flush(f) != 0) return EOF;
    f->writing = 1;
    f->buf[f->pos++] = c;
    return 0;
}

static int put(FILE *f, char c)
{
    if (f->text && c == '\n' && !(f->text == TEXT_UNIX && f->last == '\r')
        && put_raw(f, '\r') != 0) return EOF;
    f->last = c;
    return put_raw(f, c);
}

// On the screen all output should appear at once
static int finish_output(FILE *f)
{
    if (bdos_call(0x44, f->handle) == 1) return flush(f);
    return f == stderr ? flush(f) : 0;
}

size_t fwrite(const void *buf, size_t size, size_t count, FILE *f)
{
    const char *p = buf;
    size_t bytes = size * count, done = 0;
    if (bytes == 0 || start_writing(f) != 0) return 0;
    while (done < bytes && put(f, p[done]) == 0) done++;
    if (finish_output(f) != 0) return 0;
    return done / size;
}

int fputc(int c, FILE *f)
{
    if (start_writing(f) != 0 || put(f, c) != 0 || finish_output(f) != 0)
        return EOF;
    return (uint8_t)c;
}

int fputs(const char *s, FILE *f)
{
    size_t n = strlen(s);
    return n == 0 || fwrite(s, 1, n, f) == n ? 0 : EOF;
}

int putchar(int c)
{
    return fputc(c, stdout);
}

int puts(const char *s)
{
    return fputs(s, stdout) == EOF ? EOF : fputc('\n', stdout);
}

// ---- Reading ----

static int get_raw(FILE *f)
{
    if (f->pos == f->len) {
        if (f == stdin) flush(stdout);
        int64_t n = __read(f->handle, f->buf, BUFSIZ);
        f->pos = f->len = 0;
        if (n < 0) return fail(f, n);
        if (n == 0) {
            f->eof = 1;
            return EOF;
        }
        f->len = n;
    }
    return (uint8_t)f->buf[f->pos++];
}

int fgetc(FILE *f)
{
    if (!f->can_read) return fail(f, ERR_ACCESS);
    if (f->writing && flush(f) != 0) return EOF;
    if (f->pushed) {
        int c = f->pushed - 1;
        f->pushed = 0;
        return c;
    }
    if (f->eof) return EOF;

    int c = get_raw(f);
    if (!f->text) return c;
    if (c == CTRL_Z && f->text == TEXT_DOS) {
        f->pos--;
        f->eof = 1;
        return EOF;
    }
    if (c == '\r') {
        int next = get_raw(f);
        if (next == '\n') return '\n';
        if (next != EOF) f->pos--;
    }
    return c;
}

int getchar(void)
{
    return fgetc(stdin);
}

int ungetc(int c, FILE *f)
{
    if (c == EOF || f->pushed || f->writing) return EOF;
    f->pushed = (uint8_t)c + 1;
    f->eof = 0;
    return (uint8_t)c;
}

size_t fread(void *buf, size_t size, size_t count, FILE *f)
{
    char *p = buf;
    size_t bytes = size * count, done = 0;
    while (done < bytes) {
        int c = fgetc(f);
        if (c == EOF) break;
        p[done++] = c;
        if (f->text) continue;
        size_t n = f->len - f->pos;             // rest of the buffer in one
                                                // piece
        if (n > bytes - done) n = bytes - done;
        memcpy(p + done, f->buf + f->pos, n);
        f->pos += n;
        done += n;
    }
    return size == 0 ? 0 : done / size;
}

char *fgets(char *buf, int size, FILE *f)
{
    int n = 0;
    while (n < size - 1) {
        int c = fgetc(f);
        if (c == EOF) {
            if (n == 0 || f->error) return 0;
            break;
        }
        buf[n++] = c;
        if (c == '\n') break;
    }
    buf[n] = 0;
    return buf;
}

// ---- Position ----

int fseek(FILE *f, long offset, int from)
{
    if (f->writing && flush(f) != 0) return -1;
    if (from == SEEK_CUR)                       // subtract what is already
                                                // buffered
        offset -= f->len - f->pos + (f->pushed != 0);
    int64_t r = seek(f, offset, from);
    if (r < 0) return __set_errno(r);
    f->pushed = f->pos = f->len = 0;
    f->eof = 0;
    return 0;
}

long ftell(FILE *f)
{
    if (f->writing && flush(f) != 0) return -1;
    int64_t r = seek(f, 0, SEEK_CUR);
    if (r < 0) return __set_errno(r);
    return r - (f->len - f->pos) - (f->pushed != 0);
}

void rewind(FILE *f)
{
    fseek(f, 0, SEEK_SET);
    f->error = 0;
}

int fgetpos(FILE *f, fpos_t *pos)
{
    *pos = ftell(f);
    return *pos < 0 ? -1 : 0;
}

int fsetpos(FILE *f, const fpos_t *pos)
{
    return fseek(f, *pos, SEEK_SET);
}

int  feof(FILE *f)      { return f->eof; }
int  ferror(FILE *f)    { return f->error; }
void clearerr(FILE *f)  { f->eof = f->error = 0; }
int  fileno(FILE *f)    { return f->handle; }
void __set_text(FILE *f, int text) { f->text = text; }

// ---- Opening and closing ----

static FILE *free_file(void)
{
    for (int i = 0; i < FOPEN_MAX; i++)
        if (!files[i].used) return &files[i];
    errno = EMFILE;
    return 0;
}

// Use a handle from open() with a buffer. fclose() closes it, too
FILE *fdopen(int handle, const char *mode)
{
    int update = strchr(mode, '+') != 0;
    FILE *f = free_file();
    if (!f) return 0;
    memset(f, 0, sizeof *f);
    f->used      = 1;
    f->handle    = handle;
    f->can_read  = update || mode[0] == 'r';
    f->can_write = update || mode[0] != 'r';
    f->text      = strchr(mode, 'b') == 0;
    f->append    = mode[0] == 'a';
    if (f->append) seek(f, 0, SEEK_END);
    return f;
}

FILE *fopen(const char *name, const char *mode)
{
    int update = strchr(mode, '+') != 0;
    if (!free_file()) return 0;

    int64_t handle;
    switch (mode[0]) {
        case 'r':
            handle = bdos_call2(0x3D, (uint64_t)name,
                                update ? OPEN_BOTH : OPEN_READ);
            break;
        case 'a':
            handle = bdos_call2(0x3D, (uint64_t)name, OPEN_BOTH);
            if (handle != ERR_NOT_FOUND) break;
            [[fallthrough]];
        case 'w':
            handle = bdos_call2(0x3C, (uint64_t)name, 0);
            break;
        default:
            errno = EINVAL;
            return 0;
    }
    if (handle < 0) {
        __set_errno(handle);
        return 0;
    }
    return fdopen(handle, mode);
}

int fflush(FILE *f)
{
    if (f) return flush(f);
    int r = flush(stdout) | flush(stderr);
    for (int i = 0; i < FOPEN_MAX; i++)
        if (files[i].used) r |= flush(&files[i]);
    return r ? EOF : 0;
}

int fclose(FILE *f)
{
    if (!f->used) return EOF;
    int r = flush(f);
    int64_t closed = bdos_call(0x3E, f->handle);
    f->used = 0;
    if (closed < 0) return __set_errno(closed);
    return r;
}

void __stdio_close(void)
{
    fflush(0);
    for (int i = 0; i < FOPEN_MAX; i++)
        if (files[i].used) fclose(&files[i]);
}

int setvbuf(FILE *, char *, int, size_t)
{
    return 0;
}

void setbuf(FILE *, char *)
{
}

int remove(const char *name)
{
    int64_t r = bdos_call(0x41, (uint64_t)name);
    return r < 0 ? __set_errno(r) : 0;
}

int rename(const char *from, const char *to)
{
    int64_t r = bdos_call2(0x56, (uint64_t)from, (uint64_t)to);
    return r < 0 ? __set_errno(r) : 0;
}
