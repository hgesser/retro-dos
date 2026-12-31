// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// log.h: messages of the kernel, dmesg shows them

#pragma once
#include <stdint.h>

// All levels go to the buffer and to the serial ports, but see log_only_buffer()
#define LOG_NOTICE  0
#define LOG_VERBOSE 1           // the same, but also on the screen
#define LOG_WARN    2           // also on the screen: something does not work
#define LOG_CRIT    3           // also on the screen: nothing works without it

#define LOG_ENTRIES 256         // the buffer keeps this many, then it drops the oldest

// Function 120h: x0 = number of the message, from 0, x1 = pointer. If the buffer
// no longer has it, the next one that is there. Returns the number to continue
// with, ERR_NOT_FOUND = no more
struct log_entry {
    uint64_t time;              // microseconds since power-on
    uint32_t level;             // LOG_...
    char     subsystem[12];     // the part of the kernel, for example "usb"
    char     text[232];         // without a line end
};

// Function 12Bh writes a message with LOG_NOTICE: x0 = subsystem, x1 = text without a
// line end

// ---- Only in the kernel ----

// Between these two, print() and the others in bios.h write into the message. The
// serial ports show every character at once, so after a crash one sees which step it
// was. The screen shows the message when it is complete
void log_start(int level, const char *subsystem);
void log_raise(int level);      // it has become more important than expected
void log_end(void);
// With 1, the following messages only go into the buffer for dmesg, neither to the
// screen nor to the serial ports, because somebody may be working there
void log_only_buffer(int on);
void log_text(int level, const char *subsystem, const char *text);  // all at once

int64_t log_read(uint64_t number, struct log_entry *entry);
