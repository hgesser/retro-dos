// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// x86.h: what the parts of the x86 emulator share
//
//   cpu.c    the processor
//   main.c   loads the program and runs it
//   memory.c divides up the 640 KB
//   dos.c    int 21h, passes most of it on to the BDOS
//   files.c  handles, paths and searching for files
//   bios.c   the other interrupts, clock and keyboard
//   timer.c  the timer chip
//   dpmi.c   protected mode, int 31h

#pragma once
#include <stdint.h>
#include "bdos.h"
#include "cpu.h"

// Error numbers of MS-DOS
#define DOS_FUNCTION    0x01        // no such function
#define DOS_NOT_FOUND   0x02
#define DOS_PATH        0x03
#define DOS_TOO_MANY    0x04
#define DOS_ACCESS      0x05
#define DOS_HANDLE      0x06
#define DOS_MCB         0x07        // memory management is damaged
#define DOS_MEMORY      0x08
#define DOS_BLOCK       0x09        // no such memory block
#define DOS_FORMAT      0x0B
#define DOS_DRIVE       0x0F
#define DOS_CURRENT     0x10
#define DOS_DEVICE      0x11
#define DOS_NO_MORE     0x12        // no more files
#define DOS_SEEK        0x19
#define DOS_EXISTS      0x50

// ---- main.c ----

extern uint16_t psp;                // segment of the running program

// Before the program: the program segment prefix, PSP
#define PSP_TOP         0x02        // segment after the memory
#define PSP_HANDLES     0x18        // 20 bytes, FFh = free
#define PSP_END         0x0A        // int 22h to 24h, where to go on at the end
#define PSP_PARENT      0x16        // the program that started this one
#define PSP_ENV         0x2C
#define PSP_COUNT       0x32        // number of handles
#define PSP_TABLE       0x34        // where they are
#define PSP_FCB1        0x5C
#define PSP_FCB2        0x6C
#define PSP_TAIL        0x80        // length and parameters

[[noreturn]] void finish(int code);
// Load a program part to a segment, for int 21h, function 4Bh, AL = 3.
// 0 = OK, otherwise an error number of MS-DOS
int  load_overlay(const char *path, unsigned segment, unsigned relocation);
void copy_text(char *dst, const char *src, int size);
void warn(const char *text);        // message on a line of its own

// ---- memory.c ----

#define MEMORY_TOP 0xA000           // segment after the 640 KB

void     memory_init(void);
// Segment of a free block, 0 = no room. *largest gets the largest free size.
// All sizes are in paragraphs of 16 bytes
unsigned memory_get(unsigned size, unsigned owner, unsigned *largest);
int      memory_release(unsigned segment);      // 0 = OK, or error number
int      memory_resize(unsigned segment, unsigned size, unsigned *largest);
void     memory_owner(unsigned segment, unsigned owner);
extern unsigned memory_first;       // segment of the first control block

// ---- dos.c ----

void dos_init(void);
int  end_program(int code);         // like dos_call()
int  dos_call(void);                // int 21h, 1 = end cpu_run()

// ---- files.c ----

void files_init(void);
int  dos_error(int64_t error);      // ERR_... -> error number of MS-DOS

// All of these return a negative ERR_... in case of an error
int device_name(const char *path);          // 0 = no device
int64_t handle_open(const char *path, int mode);
int64_t handle_create(const char *path, int attr, int only_new);
int64_t handle_close(unsigned handle);
int64_t handle_read(unsigned handle, void *buf, unsigned n);
int64_t handle_write(unsigned handle, const void *buf, unsigned n);
int64_t handle_seek(unsigned handle, int64_t offset, int from);
int64_t handle_duplicate(unsigned handle);
int64_t handle_replace(unsigned handle, unsigned target);
int64_t handle_time(unsigned handle, uint16_t *date, uint16_t *time);
int64_t handle_set_time(unsigned handle, unsigned date, unsigned time);
int     handle_info(unsigned handle);       // as from function 44h, -1 = none
int     handle_is_console(unsigned handle);

// The BDOS and the programs we start only know handles 0 to 2 as they were at
// the start. Between these two calls they are as our program set them
void std_begin(void);
void std_end(void);

// Path from the program -> path for the BDOS, PATH_SIZE characters
void dos_path(char *dst, const char *src);
void new_name(char *path);          // upper case, if it does not exist yet
// Full path in which every part has at most 8.3 characters, 0 = OK
int  short_path(char *dst, const char *src);
int  find_first(const char *pattern, int attributes, uint8_t *dta);
int  find_next(uint8_t *dta);               // 0 = found, or error number
// Name -> 11 characters without a point, "*" becomes "?"
const char *split_name(char *dst, const char *src);
char upper(char c);                         // also umlauts (CP437)

// The same with file control blocks, 0 = found or done, or error number
int fcb_find(uint8_t *fcb, uint8_t *dta, int first);
int fcb_delete(uint8_t *fcb);
int fcb_rename(uint8_t *fcb);

// ---- video.c ----

void video_init(void);
void video_interrupt(void);         // int 10h
void video_poll(void);              // show what is new in the memory
// Between these two calls the BDOS or another program may print
void video_begin(void);
void video_end(void);
int  video_is_full(void);           // the program has a screen of its own
void video_leave(void);             // the program ends, only messages follow
unsigned video_in(unsigned port);
void video_out(unsigned port, unsigned value);
void write_console(const char *s, unsigned n);

// ---- bios.c ----

#define BDA 0x40                    // segment with the variables of the BIOS

void bios_init(void);
void bios_poll(void);               // between the instructions
// Time in steps of the timer
void bios_update_clock(uint64_t now);
void bios_restart_tick(uint64_t now);

// ---- timer.c ----

void     timer_init(uint64_t now);
uint64_t timer_now(void);           // 1193182 per second
unsigned timer_in(unsigned port);
void     timer_out(unsigned port, unsigned value);
void set_carry(int on);             // for the caller of the interrupt
void set_zero(int on);
int  retry(void);                   // execute the interrupt again later
int  control_c(void);               // Ctrl-C was pressed: int 23h
unsigned vector_segment(int nr);
int  is_hooked(int nr);             // did the program change this vector?

int  key_waiting(unsigned *key);    // peek, 0 = none
void key_take(void);
void key_lines(void);               // the BDOS is going to read a line

// Routines of our own that are not interrupts of the PC
#define CALL_BREAK_END 0xF0         // return from int 23h
#define CALL_CPM       0xF1         // CALL 5
#define CALL_DPMI      0xF2         // start of protected mode
#define CALL_REAL_END  0xF3         // back from real mode
#define CALL_TO_PROTECTED 0xF4      // the program changes the mode itself
#define CALL_CALLBACK  0xD0         // from real to protected mode
#define CALLBACKS      16
#define STUB(nr)       ((nr) * 4)   // offset in the BIOS segment
#define FAR_RETURN     0x500        // RETF, behind the routines

// Error in the program that it does not handle itself: text and address
[[noreturn]] void fatal(const char *text, unsigned segment, uint32_t offset);

// ---- dpmi.c ----

void dpmi_info(void);               // int 2Fh, function 1687h
void dpmi_start(void);
void dpmi_real_end(void);
void dpmi_callback(int nr);
void dpmi_switch(int protected);
int  dpmi_call(int nr);             // like cpu_call()
int  dpmi_hardware(int nr);         // 0 = no routine in protected mode
