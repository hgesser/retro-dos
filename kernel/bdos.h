// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bdos.h

#pragma once
#include <stdint.h>
#include "devices.h"

// The order must match vectors.S
struct frame {
    uint64_t x[31];
    uint64_t elr;
    uint64_t spsr;
    uint64_t pad;           // keeps the stack divisible by 16
};

void bdos(struct frame *f);

// Errors, as negative return values
#define ERR_NOT_FOUND -1        // file not found, read error
#define ERR_DRIVE     -2        // no such drive
#define ERR_PATH      -3        // path not found
#define ERR_TOO_MANY  -4        // too many open files
#define ERR_ACCESS    -5        // access denied
#define ERR_HANDLE    -6        // handle is not open
#define ERR_SEEK      -7        // invalid position
#define ERR_NAME      -8        // invalid file name
#define ERR_FULL      -9        // disk full
#define ERR_EXISTS    -10       // name already exists
#define ERR_NOT_EMPTY -11       // directory is not empty
#define ERR_CURRENT   -12       // is a current directory
#define ERR_DEVICE    -13       // source and target on different drives
#define ERR_INVALID   -14       // no such date or time
#define ERR_BREAK     -15       // cancelled with Ctrl-C

#define ERR_END       -16       // end of redirected input
#define ERR_FORMAT    -17       // program is damaged
#define ERR_VERSION   -18       // program needs a newer Retro-DOS
#define ERR_MEMORY    -19       // not enough memory for the program
#define ERR_FOREIGN   -20       // not made for Retro-DOS, maybe for MS-DOS

#define ERR_NETWORK   -21       // no network, or we have no address yet
#define ERR_NO_ANSWER -22       // nobody has answered
#define ERR_REFUSED   -23       // the other side does not want a connection
#define ERR_BROKEN    -24       // the connection was interrupted

#define PROG_MAX      8         // this many programs fit into memory

#define CTRL_C        0x03
#define CTRL_Z        0x1A      // end of input
#define EXIT_BREAK    255       // exit code after Ctrl-C
#define EXIT_ABORT    3         // after abort()
#define BRK_ABORT     0xAB0     // "brk #BRK_ABORT" ends the program and shows who called it

// Values for function 33h
#define BREAK_QUERY   0         // was Ctrl-C pressed?
#define BREAK_HANDLE  1         // from now on handle it ourselves, do not end
#define BREAK_CLEAR   2         // dealt with
#define BREAK_DEFAULT 3         // it ends the program again
#define BREAK_SET     4         // not dealt with after all, the program above shall see it

// Environment variables: "NAME=value", each ending with 0, then one more 0.
// Every program gets its own copy, dos_main(args, env). As in DOS, the bytes 1
// and 0 follow and then the full path of the program
#define ENV_SIZE      4096

// Date and time for functions 2Ah to 2Dh
struct date_time {
    uint16_t year;              // 1980 to 2099
    uint8_t  month, day;
    uint8_t  weekday;           // 0 = Sunday
    uint8_t  hour, minute, second, hundredth;
};

// These handles are always open
#define HANDLE_IN     0         // keyboard
#define HANDLE_OUT    1         // screen
#define HANDLE_ERR    2         // screen, for error messages

#define OPEN_READ     0         // mode for function 3Dh
#define OPEN_WRITE    1
#define OPEN_BOTH     2

#define SEEK_FROM_START 0       // origin for function 42h
#define SEEK_FROM_POS   1
#define SEEK_FROM_END   2

#define PATH_SIZE 260           // longest path including the final 0

// Function 36h: x0 = drive (0 = current, 1 = A:, ...), x1 = pointer
struct drive_info {
    char     label[12];         // volume label, may be empty
    uint64_t total;             // size in bytes
    uint64_t free;              // free part of it
};

#define FILE_HIDDEN 0x02
#define FILE_DIR    0x10

// Functions 4Eh (x0 = pattern, x1 = pointer) and 4Fh (x0 = pointer) return 0 =
// found, -1 = no more, -2 = no such drive, -3 = path not found
struct find_data {
    // Notes for the BDOS
    uint32_t mount;             // which medium, see fat.h
    uint32_t reserved;
    uint32_t cluster, index;
    char     pattern[128];
    // Result
    char     name[256];         // long name, or else the short one
    char     short_name[13];
    uint8_t  attr;
    uint16_t date;              // year-1980, month, day (7/4/5 bits)
    uint16_t time;              // hour, minute, second/2 (5/6/5)
    uint32_t size;
};

// Call from a program: number in x8, parameter in x0
static inline uint64_t bdos_call(uint64_t nr, uint64_t arg)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}

// the same with two parameters, x0 and x1
static inline uint64_t bdos_call2(uint64_t nr, uint64_t arg0, uint64_t arg1)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg0;
    register uint64_t x1 asm("x1") = arg1;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1) : "memory");
    return x0;
}

// ... and with three
static inline uint64_t bdos_call3(uint64_t nr, uint64_t arg0, uint64_t arg1,
                                  uint64_t arg2)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg0;
    register uint64_t x1 asm("x1") = arg1;
    register uint64_t x2 asm("x2") = arg2;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1), "r"(x2) : "memory");
    return x0;
}

// Functions that wait call this again and again. It keeps network and devices
// going and ends the program if Ctrl-C was pressed
void keep_waiting(void);
char read_key(void);            // wait for a key
int  key_or_message(void);            // the same, 0 = a message is waiting
char next_sequence_key(void);   // next character of an ESC sequence, 0 = end
// Enter a line (line.c), in COMMAND.COM also with earlier lines and name
// completion. 0 = OK, or ERR_BREAK
int read_line(uint8_t *buf, int in_shell);
uint64_t run_user(uint64_t entry, uint64_t stack_top, const char *args,
                  const char *env);
// env = environment variables, 0 = those of the caller. Returns 0 = the program
// ran, otherwise ERR_...
int exec(const char *name, const char *args, const char *env);
uint64_t exec_code(void);
unsigned exec_level(void);     // number of loaded programs
const char *exec_environment(void);   // variables of the running program
int *exec_handles_break(void); // program handles Ctrl-C itself
[[noreturn]] void exit_user(uint64_t code);

