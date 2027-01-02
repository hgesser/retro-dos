// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// termios.c: reading from the keyboard, see termios.h

#include <errno.h>
#include <netname.h>
#include <screen.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include <termios.h>
#include "internal.h"

#define CTRL_D 4

static const struct termios usual = {
    .c_iflag = ICRNL | IXON, .c_oflag = OPOST | ONLCR, .c_cflag = CS8 | CREAD,
    .c_lflag = ISIG | ICANON | ECHO | ECHOE | ECHOK | ECHOCTL | IEXTEN,
    .c_cc = { [VINTR] = CTRL_C, [VQUIT] = 28, [VERASE] = 127, [VKILL] = 21, [VEOF] = CTRL_D,
              [VMIN] = 1, [VSTART] = 17, [VSTOP] = 19, [VSUSP] = 26 },
    .c_ispeed = B38400, .c_ospeed = B38400,
};
static struct termios now;
static int changed = 0;                 // otherwise the line editor of the BDOS reads

static int no_terminal(int handle)
{
    if (bdos_call(0x44, handle) == 1) return 0;
    errno = ENOTTY;
    return 1;
}

int tcgetattr(int handle, struct termios *t)
{
    if (no_terminal(handle)) return -1;
    *t = changed ? now : usual;
    return 0;
}

int tcsetattr(int handle, int when, const struct termios *t)
{
    if (no_terminal(handle)) return -1;
    if (when == TCSAFLUSH) tcflush(handle, TCIFLUSH);
    now = *t;
    changed = (t->c_lflag & (ICANON | ECHO | ISIG)) != (ICANON | ECHO | ISIG);
    __break_is_key(!(t->c_lflag & ISIG));
    return 0;
}

int tcflush(int handle, int what)
{
    if (no_terminal(handle)) return -1;
    if (what != TCOFLUSH)
        while (bdos_call(0x0B, 0) && !bdos_call(0x33, BREAK_QUERY)) bdos_call(0x08, 0);
    return 0;
}

int tcdrain(int handle)
{
    return no_terminal(handle) ? -1 : 0;        // it is already on the screen
}

void cfmakeraw(struct termios *t)
{
    t->c_iflag &= ~(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    t->c_oflag &= ~OPOST;
    t->c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    t->c_cc[VMIN]  = 1;
    t->c_cc[VTIME] = 0;
}

int ioctl(int handle, unsigned long what, ...)
{
    va_list args;
    va_start(args, what);
    void *to = va_arg(args, void *);
    va_end(args);
    if (no_terminal(handle)) return -1;
    if (what == TIOCGWINSZ) {
        *(struct winsize *)to = (struct winsize){ SCREEN_HEIGHT, SCREEN_WIDTH, 0, 0 };
    } else if (what == FIONREAD) {
        *(int *)to = bdos_call(0x0B, 0) != 0;
    } else {
        errno = EINVAL;
        return -1;
    }
    return 0;
}

// ---- Reading keys without the line editor ----

static void echo(char c)
{
    if (!(now.c_lflag & ECHO)) return;
    if (c == '\n') bdos_call3(0x40, HANDLE_OUT, (uint64_t)"\r\n", 2);
    else           bdos_call3(0x40, HANDLE_OUT, (uint64_t)&c, 1);
}

// The next character, or ERR_BREAK. Without ISIG Ctrl-C is a character, too
static int get_key(void)
{
    int c = bdos_call(0x08, 0);
    if (c == CTRL_C) {
        if (now.c_lflag & ISIG) return ERR_BREAK;
        bdos_call(0x33, BREAK_CLEAR);
    }
    return c == '\r' && now.c_iflag & ICRNL ? '\n' : c;
}

// A line that does not appear on the screen, for passwords. It ends with \n. The rest of a
// line that is longer than the buffer is lost
static int64_t read_hidden_line(char *buf, size_t size)
{
    size_t n = 0;
    for (;;) {
        int c = get_key();
        if (c < 0) return c;
        if (c == '\b' || c == 127) {
            if (n > 0) n--;
        } else if (c == '\n' || c == '\r') {
            buf[n++] = '\n';
            return n;
        } else if (c == CTRL_D || c == CTRL_Z) {
            return n;
        } else if (n < size - 1) {
            buf[n++] = c;
            echo(c);
        }
    }
}

static int64_t read_keys(char *buf, size_t size)
{
    const size_t least = now.c_cc[VMIN];
    const uint64_t pause = now.c_cc[VTIME] * 100000UL;
    uint64_t start = net_micros();
    size_t n = 0;
    while (n < size) {
        while (!bdos_call(0x0B, 0)) {
            if (least == 0 ? net_micros() - start >= pause
                : n >= least || (pause && n > 0 && net_micros() - start >= pause))
                return n;
        }
        int c = get_key();
        if (c < 0) return c;
        echo(buf[n++] = c);
        start = net_micros();
    }
    return n;
}

int64_t __read(int handle, void *buf, size_t size)
{
    for (;;) {
        int64_t n;
        if (changed && size > 0 && bdos_call(0x44, handle) == 1) 
            n = now.c_lflag & ICANON ? read_hidden_line(buf, size) : read_keys(buf, size);
        else
            n = bdos_call3(0x3F, handle, (uint64_t)buf, size);
        if (n != ERR_BREAK || __check_break(1) <= 0) return n;   // otherwise once more
    }
}
