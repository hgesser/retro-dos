// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// terminal.c: screen and keyboard of Retro-DOS in a terminal of macOS or Linux, see bdos.h

#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>
#include "bdos.h"
#include "cp437.h"
#include "screen.h"

static struct termios before;
static int changed = 0;

static uint8_t keys[256];               // read, but not fetched yet
static int     count = 0;

// ---- The terminal ----

static void restore(void)
{
    if (changed) tcsetattr(STDIN_FILENO, TCSANOW, &before);
    changed = 0;
}

static void stop(int number)
{
    restore();
    signal(number, SIG_DFL);
    raise(number);
}

// Keys arrive at once, without echo, and Ctrl-C is a key
static void single_keys(void)
{
    static int started = 0;
    if (started) return;
    started = 1;
    if (tcgetattr(STDIN_FILENO, &before) != 0) return;
    struct termios t = before;
    t.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    t.c_iflag &= ~(ICRNL | INLCR | IXON);
    t.c_cc[VMIN]  = 1;
    t.c_cc[VTIME] = 0;
    changed = 1;
    atexit(restore);
    signal(SIGTERM, stop);
    signal(SIGHUP, stop);
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
}

static void write_all(const char *s, size_t n)
{
    while (n > 0) {
        ssize_t done = write(STDOUT_FILENO, s, n);
        if (done <= 0) return;
        s += done;
        n -= done;
    }
}

// Retro-DOS has 30 lines. Many terminals can change their size
static void make_room(void)
{
    static int done = 0;
    struct winsize size;
    char s[40];
    if (done) return;
    done = 1;
    fflush(stdout);
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) != 0) return;
    if (size.ws_row >= SCREEN_HEIGHT && size.ws_col >= SCREEN_WIDTH) return;
    int rows    = size.ws_row > SCREEN_HEIGHT ? size.ws_row : SCREEN_HEIGHT;
    int columns = size.ws_col > SCREEN_WIDTH ? size.ws_col : SCREEN_WIDTH;
    write_all(s, snprintf(s, sizeof s, "\x1b[8;%d;%dt", rows, columns));
    usleep(100000);
}

// ---- Characters ----

static int to_utf8(char *s, uint32_t c)
{
    if (c < 0x80) {
        s[0] = c;
        return 1;
    }
    if (c < 0x800) {
        s[0] = 0xC0 | c >> 6;
        s[1] = 0x80 | (c & 0x3F);
        return 2;
    }
    s[0] = 0xE0 | c >> 12;
    s[1] = 0x80 | (c >> 6 & 0x3F);
    s[2] = 0x80 | (c & 0x3F);
    return 3;
}

static void print(const uint8_t *text, size_t n)
{
    char s[3 * 512];
    make_room();
    while (n > 0) {
        int used = 0;
        for (; n > 0 && used < (int)sizeof s - 3; n--, text++) {
            int control = *text == '\x1b' || *text == '\n' || *text == '\r' || *text == '\b';
            used += to_utf8(s + used, control ? *text : cp437_glyph(*text));
        }
        write_all(s, used);
    }
}

static void read_keys(int wait)         // in milliseconds, -1 = until there is a key
{
    static uint32_t c;                  // character of several bytes
    static int more = 0;
    struct pollfd p = { .fd = STDIN_FILENO, .events = POLLIN };
    single_keys();
    while (count < (int)sizeof keys && poll(&p, 1, wait) > 0) {
        uint8_t b;
        if (read(STDIN_FILENO, &b, 1) != 1) {       // end of the input
            if (count == 0) keys[count++] = 26;
            return;
        }
        wait = 0;
        if (more > 0 && (b & 0xC0) == 0x80) {
            c = c << 6 | (b & 0x3F);
            if (--more == 0 && cp437_from_unicode(c)) keys[count++] = cp437_from_unicode(c);
        } else if (b < 0x80) {
            keys[count++] = b;
            more = 0;
        } else {
            more = b >= 0xF0 ? 3 : b >= 0xE0 ? 2 : 1;
            c = b & (0x3F >> more);
        }
    }
}

// ---- Functions of the BDOS ----

long terminal_clock(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 100 + t.tv_nsec / 10000000;
}

static uint64_t ctrl_c(int what)
{
    if (what == BREAK_HANDLE) return 0;
    read_keys(0);
    uint8_t *found = memchr(keys, CTRL_C, count);
    if (found && what == BREAK_CLEAR) {
        memmove(found, found + 1, keys + count - found - 1);
        count--;
    }
    return found != 0;
}

static uint8_t wait_for_key(void)
{
    while (count == 0) read_keys(-1);
    uint8_t key = keys[0];
    memmove(keys, keys + 1, --count);
    return key;
}

uint64_t bdos_call3(uint64_t number, uint64_t a, uint64_t b, uint64_t c)
{
    switch (number) {
        case 0x08:
            return wait_for_key();
        case 0x0B:                      // is a key waiting?
            if (count == 0) read_keys(1);
            return count > 0;
        case 0x33:
            return ctrl_c(a);
        case 0x40:
            print((const uint8_t *)b, c);
            return c;
        case 0x102:                     // nobody knows what the terminal shows
            for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) ((uint16_t *)a)[i] = 0x0720;
            return 0;
    }
    return -1;
}
