// Retro-DOS, C library
// SPDX-License-Identifier: GPL-2.0-or-later
// termios.h: how read() gets keys from the keyboard. The settings belong to the program:
// those it starts begin with the usual ones, and nothing has to be restored at its end
#pragma once
#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned tcflag_t;
typedef unsigned char cc_t;
typedef unsigned speed_t;

#define NCCS 20
struct termios {
    tcflag_t c_iflag, c_oflag, c_cflag, c_lflag;
    cc_t     c_cc[NCCS];
    speed_t  c_ispeed, c_ospeed;
};

// These have an effect
#define ICRNL  0x0100               // c_iflag: Enter is \n instead of \r
#define ISIG   0x0001               // c_lflag: Ctrl-C ends the program or is SIGINT
#define ICANON 0x0002               // whole lines
#define ECHO   0x0008               // what is typed appears on the screen
#define VMIN   6                    // c_cc, without ICANON: wait for that many characters,
#define VTIME  5                    // or for that many tenths of a second

// And these only exist
#define IGNBRK 0x0001
#define BRKINT 0x0002
#define PARMRK 0x0008
#define INPCK  0x0010
#define ISTRIP 0x0020
#define INLCR  0x0040
#define IGNCR  0x0080
#define IXON   0x0400
#define IXANY  0x0800
#define IXOFF  0x1000
#define OPOST  0x0001
#define ONLCR  0x0004
#define CS8    0x0030
#define CSIZE  0x0030
#define CREAD  0x0080
#define PARENB 0x0100
#define ECHOE  0x0010
#define ECHOK  0x0020
#define ECHONL 0x0040
#define ECHOCTL 0x0200
#define NOFLSH 0x0080
#define TOSTOP 0x0100
#define IEXTEN 0x8000
#define VINTR  0
#define VQUIT  1
#define VERASE 2
#define VKILL  3
#define VEOF   4
#define VSTART 8
#define VSTOP  9
#define VSUSP  10
#define VEOL   11
#define B9600   9600
#define B38400  38400
#define B115200 115200

#define TCSANOW   0
#define TCSADRAIN 1
#define TCSAFLUSH 2                 // forgets what was typed ahead
#define TCIFLUSH  0
#define TCOFLUSH  1
#define TCIOFLUSH 2

int  tcgetattr(int handle, struct termios *t);
int  tcsetattr(int handle, int when, const struct termios *t);
int  tcflush(int handle, int what);
int  tcdrain(int handle);
void cfmakeraw(struct termios *t);
static inline speed_t cfgetispeed(const struct termios *t) { return t->c_ispeed; }
static inline speed_t cfgetospeed(const struct termios *t) { return t->c_ospeed; }
static inline int cfsetispeed(struct termios *t, speed_t s) { t->c_ispeed = s; return 0; }
static inline int cfsetospeed(struct termios *t, speed_t s) { t->c_ospeed = s; return 0; }

#ifdef __cplusplus
}
#endif
