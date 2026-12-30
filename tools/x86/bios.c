// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// bios.c: interrupts of the PC except for int 21h, clock and keyboard. The screen
// is in video.c

#include <keyboard.h>
#include <libintl.h>
#include <string.h>
#include <time.h>
#include "util.h"
#include "x86.h"

void __clock_init(void);            // of the library, see time.c

#define TEXT_BREAK "^C\r\n"

#define BDA_TICKS 0x6C

// ---- Vectors ----

unsigned vector_segment(int nr)
{
    return read16(0, nr * 4 + 2);
}

int is_hooked(int nr)
{
    return vector_segment(nr) != BIOS_SEGMENT
           || read16(0, nr * 4) != (unsigned)STUB(nr);
}

// The caller gets its flags back from the stack, so change them there
static void change_flag(unsigned flag, int on)
{
    unsigned f = read16(cpu.s[SS], cpu.r[SP].x + 4);
    write16(cpu.s[SS], cpu.r[SP].x + 4, on ? f | flag : f & ~flag);
}

void set_carry(int on) { change_flag(FLAG_CARRY, on); }
void set_zero(int on)  { change_flag(FLAG_ZERO, on); }

// Waiting must not stop the clock of the program. So we go back to our
// instruction F1h and let the main loop continue
int retry(void)
{
    cpu.ip -= 2;
    cpu.interrupt = 1;
    return 1;
}

// ---- Clock ----

#define TICK 0x10000                // in steps of the timer, see timer.c

static uint64_t clock_start;
static uint32_t ticks_at_start, last_ticks = 0;     // 18.2 per second
static unsigned waiting_ticks = 0;

static uint32_t ticks_of(uint64_t hundredths)
{
    return hundredths * 182065 / 1000000;
}

void bios_update_clock(uint64_t now)
{
    uint32_t ticks = (now - clock_start) / TICK;
    if (ticks == last_ticks) return;
    waiting_ticks += ticks - last_ticks;
    if (waiting_ticks > 4) waiting_ticks = 4;
    last_ticks = ticks;
    ticks = (ticks_at_start + ticks) % 0x1800B0;    // one day
    write16(BDA, BDA_TICKS, ticks & 0xFFFF);
    write16(BDA, BDA_TICKS + 2, ticks >> 16);
}

// The next tick is a whole period away
void bios_restart_tick(uint64_t now)
{
    bios_update_clock(now);
    clock_start += (now - clock_start) % TICK;
}

// ---- Keyboard ----

// Some programs look into the buffer of the BIOS instead of calling int 16h. So
// the next key is really there, and the program may also remove it itself

#define BDA_SHIFT 0x17              // state of Shift, Ctrl and Alt
#define BDA_HEAD  0x1A              // next key
#define BDA_TAIL  0x1C              // behind the last one, equal = empty
#define KEYS      0x1E
#define KEYS_END  0x3E

static int reads_keys  = 0;         // the program calls functions for keys
static int reads_lines = 0;         // it leaves editing the line to us

static int buffer_empty(void)
{
    return read16(BDA, BDA_HEAD) == read16(BDA, BDA_TAIL);
}

static unsigned next_place(unsigned place)
{
    place += 2;
    return place > KEYS && place < KEYS_END ? place : KEYS;
}

static int put_key(unsigned key)                    // 0 = buffer is full
{
    unsigned tail = read16(BDA, BDA_TAIL), next = next_place(tail);
    if (next == read16(BDA, BDA_HEAD)) return 0;
    write16(BDA, tail, key);
    write16(BDA, BDA_TAIL, next);
    return 1;
}

static void fetch_key(void)
{
    if (!buffer_empty() || !key_ready()) return;
    write8(BDA, BDA_SHIFT, key_shift());
    put_key(key_read());
}

int key_waiting(unsigned *key)
{
    reads_keys = 1;
    fetch_key();
    *key = buffer_empty() ? 0 : read16(BDA, read16(BDA, BDA_HEAD));
    return !buffer_empty();
}

void key_take(void)
{
    write16(BDA, BDA_HEAD, next_place(read16(BDA, BDA_HEAD)));
}

void key_lines(void)
{
    reads_lines = 1;
}

// Only programs with a screen of their own get the keys without asking. From
// all others we would take away what was typed for the next command
static void poll_keys(void)
{
    static int unused = 0;
    if (video_is_full() && !reads_lines) fetch_key();
    // We only know Shift, Ctrl and Alt together with a key. The program has some
    // time to look at them, then they count as released
    unused = buffer_empty() ? unused + 1 : 0;
    if (unused > 10) write8(BDA, BDA_SHIFT, 0);
}

static unsigned break_stack;        // SP before int 23h

// Called inside a DOS function. The routine of the program decides: with IRET
// the function starts again, with RETF and the carry flag the program ends
int control_c(void)
{
    if (!is_hooked(0x23)) {
        video_leave();
        out_err(TEXT_BREAK);
        finish(EXIT_BREAK);
    }
    break_stack = cpu.r[SP].x;
    cpu_push(cpu_flags());
    cpu_push(BIOS_SEGMENT);
    cpu_push(STUB(CALL_BREAK_END));
    cpu.ip    = read16(0, 0x23 * 4);
    cpu_segment(CS, vector_segment(0x23));
    return 1;
}

static int break_end(void)
{
    if (cpu.r[SP].x != break_stack && cpu.carry) return end_program(EXIT_BREAK);
    cpu.r[SP].x = break_stack;
    cpu.ip = STUB(0x21);
    return 1;
}

// A program that only computes does not call DOS, but should end with Ctrl-C,
// too. If it reads keys itself, it gets the Ctrl-C there
static void check_break(void)
{
    if (reads_keys || is_hooked(0x23) || is_hooked(0x09)) return;
    if (key_break()) {
        video_leave();
        out_err(TEXT_BREAK);
        finish(EXIT_BREAK);
    }
}

void bios_poll(void)
{
    video_poll();
    bios_update_clock(timer_now());
    check_break();
    poll_keys();
    if (cpu.hold || !cpu.interrupt) return;
    if (waiting_ticks > 0) {
        waiting_ticks--;
        cpu.halted = 0;
        if (dpmi_hardware(0x08)) return;
        if (is_hooked(0x08) || is_hooked(0x1C)) cpu_interrupt(0x08);
        else dpmi_hardware(0x1C);
    }
}

// ---- The others ----

static int keyboard(void)                   // int 16h
{
    unsigned key;
    switch (AH) {
        case 0x00:                          // wait for a key
        case 0x10:
            if (!key_waiting(&key)) return retry();
            key_take();
            cpu.r[AX].x = key;
            break;
        case 0x01:                          // is there one?
        case 0x11:
            set_zero(!key_waiting(&key));
            if (key) cpu.r[AX].x = key;
            break;
        case 0x02:                          // Shift, Ctrl, Alt
        case 0x12:
            AL = read8(BDA, BDA_SHIFT);
            if (AH == 0x12) AH = 0;
            break;
        case 0x05:                          // as if it had been typed
            AL = !put_key(cpu.r[CX].x);
    }
    return 0;
}

static unsigned bcd(unsigned n)
{
    return n / 10 << 4 | n % 10;
}

static void clock_interrupt(void)           // int 1Ah
{
    struct date_time t;
    bdos_call(0x2A, (uint64_t)&t);
    set_carry(0);
    switch (AH) {
        case 0x00:
            cpu.r[DX].x = read16(BDA, BDA_TICKS);
            cpu.r[CX].x = read16(BDA, BDA_TICKS + 2);
            AL = 0;
            break;
        case 0x02:
            CH = bcd(t.hour);
            CL = bcd(t.minute);
            DH = bcd(t.second);
            DL = 0;
            break;
        case 0x04:
            CH = bcd(t.year / 100);
            CL = bcd(t.year % 100);
            DH = bcd(t.month);
            DL = bcd(t.day);
            break;
        default:
            set_carry(1);
    }
}

static void out_hex(unsigned value, int digits)
{
    char s[9];
    s[digits] = 0;
    while (digits-- > 0) {
        s[digits] = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
    out_err(s);
}

[[noreturn]] void fatal(const char *text, unsigned segment, uint32_t offset)
{
    video_leave();
    out_err("\r\nx86: ");
    out_err(text);
    out_err(" ");
    out_hex(segment, 4);
    out_err(":");
    out_hex(offset, offset > 0xFFFF ? 8 : 4);
    out_err("\r\n");
    finish(255);
}

void cpu_invalid(void)
{
    unsigned op = read8(cpu.s[CS], cpu.ip);
    if (op == 0xFE && read8(cpu.s[CS], cpu.ip + 1) == 0x38) {
        // DOSBox calls its own code this way, the file contains nothing else
        video_leave();
        out_err("\r\nx86: ");
        message(_("This program is a part of DOSBox and only works there"));
        finish(1);
    }
    if (!is_hooked(6))
        fatal(_("Unknown instruction at"), cpu.s[CS], cpu.ip);
    cpu_interrupt(6);
}

void cpu_protected(void)
{
    fatal(_("The program needs protected mode, instruction at"), cpu.s[CS],
          cpu.ip);
}

// CALL 5 as in CP/M, with the number in CL. On the stack are offset and segment
// from the call in the PSP, then the offset to return to. Turn that into int 21h
static void cpm_call(void)
{
    cpu_pop();
    unsigned segment = cpu_pop(), offset = cpu_pop();
    cpu_push(cpu_flags());
    cpu_push(segment);
    cpu_push(offset);
    AH = CL;
    cpu.ip    = read16(0, 0x21 * 4);
    cpu_segment(CS, vector_segment(0x21));
}

int cpu_call(int nr)
{
    if (cpu.protected) return dpmi_call(nr);
    if (nr >= CALL_CALLBACK && nr < CALL_CALLBACK + CALLBACKS) {
        dpmi_callback(nr - CALL_CALLBACK);
        return 0;
    }
    switch (nr) {
        case 0x00:
            fatal(_("Division by zero at"), read16(cpu.s[SS], cpu.r[SP].x + 2),
                  read16(cpu.s[SS], cpu.r[SP].x));
        case 0x08:                          // clock
            cpu_interrupt(0x1C);
            break;
        case 0x10: video_interrupt();       break;
        case 0x11: cpu.r[AX].x = 0x0020;      break;  // equipment: color screen
        case 0x12: cpu.r[AX].x = 640;         break;  // memory in KB
        case 0x13:                          // disks: only via DOS
            AH = 1;
            set_carry(1);
            break;
        case 0x14: AH = 0x80;               break;  // serial port: time limit
        case 0x15:
            set_carry(1);
            AH = 0x86;                      // no such function
            break;
        case 0x16: return keyboard();
        case 0x17: AH = 0x01;               break;  // printer: time limit
        case 0x18:
        case 0x19:                          // start the PC again
        case 0x20: finish(0);
        case 0x1A: clock_interrupt();       break;
        case 0x21: return dos_call();
        case 0x25:                          // blocks of a disk
        case 0x26:
            cpu.r[AX].x = 0x0C02;
            cpu.carry = 1;
            // Returns without taking the flags from the stack
            cpu.ip = FAR_RETURN;
            break;
        case 0x27:
            warn(_("Programs cannot stay in memory"));
            finish(0);
        case 0x29: {                        // fast output
            char c = AL;
            write_console(&c, 1);
            break;
        }
        case 0x2F:                                  // extensions of DOS
            if (cpu.r[AX].x == 0x1213)              // character in upper case
                AL = upper(read8(cpu.s[SS], cpu.r[SP].x + 6));
            if (cpu.r[AX].x == 0x1687) dpmi_info();
            break;
        case 0x33: cpu.r[AX].x = 0;           break;  // no mouse
        case CALL_BREAK_END: return break_end();
        case CALL_CPM: cpm_call();          break;
        case CALL_DPMI: dpmi_start();       break;
        case CALL_REAL_END: dpmi_real_end();        break;
        case CALL_TO_PROTECTED: dpmi_switch(1);     break;
    }
    return 0;
}

// ---- Ports ----

unsigned cpu_in(unsigned port)
{
    static unsigned changing = 0;
    changing++;
    switch (port) {
        case 0x20: return 0;                        // no interrupt is waiting
        case 0x40: case 0x41: case 0x42: case 0x43:
        case 0x61: return timer_in(port);
        // Programs wait for the electron beam of the graphics card
        case 0x3BA:
        case 0x3DA: return changing & 1 ? 0x09 : 0x00;
        default:   return video_in(port);
    }
}

void cpu_out(unsigned port, unsigned value)
{
    if ((port >= 0x40 && port <= 0x43) || port == 0x61) timer_out(port, value);
    else                                                video_out(port, value);
}

// ---- Start ----

void bios_init(void)
{
    struct date_time t;
    __clock_init();
    for (int i = 0; i < 256; i++) {
        uint8_t *code = address(BIOS_SEGMENT, STUB(i));
        code[0] = 0xF1;
        code[1] = i;
        code[2] = 0xCF;                     // IRET
        // Vectors from 60h on belong to the programs
        if (i < 0x60) {
            write16(0, i * 4, STUB(i));
            write16(0, i * 4 + 2, BIOS_SEGMENT);
        }
    }
    write8(BIOS_SEGMENT, FAR_RETURN, 0xCB);
    write8(0xFFFF, 0, 0xEA);                // the PC starts here: end
    write16(0xFFFF, 1, STUB(0x19));
    write16(0xFFFF, 3, BIOS_SEGMENT);
    memcpy(address(0xFFFF, 5), "12/30/26", 8);
    write8(0xFFFF, 0x0E, 0xFB);             // type of computer: PC/XT

    write16(BDA, 0x10, 0x0020);
    write16(BDA, 0x13, 640);
    write16(BDA, BDA_HEAD, KEYS);           // keyboard buffer is empty
    write16(BDA, BDA_TAIL, KEYS);
    write16(BDA, 0x80, KEYS);
    write16(BDA, 0x82, KEYS_END);
    video_init();

    clock_start = timer_now();
    timer_init(clock_start);
    bdos_call(0x2A, (uint64_t)&t);
    ticks_at_start = ticks_of(((t.hour * 60 + t.minute) * 60 + t.second) * 100
                              + t.hundredth);
    write16(BDA, BDA_TICKS, ticks_at_start & 0xFFFF);
    write16(BDA, BDA_TICKS + 2, ticks_at_start >> 16);
}
