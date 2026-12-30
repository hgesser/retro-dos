// Retro-DOS
// bios.c: interrupts of the PC except for int 21h, clock and keyboard. The screen
// is in video.c

#include <keyboard.h>
#include <libintl.h>
#include <string.h>
#include <time.h>
#include "util.h"
#include "x86.h"

void __clock_init(void);            // of the library, see time.c

// In the BIOS segment, behind the routines
#define FAR_RETURN 0x500            // RETF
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
    unsigned f = read16(cpu.s[SS], cpu.r[SP] + 4);
    write16(cpu.s[SS], cpu.r[SP] + 4, on ? f | flag : f & ~flag);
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

static clock_t  last_clock = 0;
static uint32_t ticks_at_start, last_ticks = 0;     // 18.2 per second
static unsigned waiting_ticks = 0;

static uint32_t ticks_of(uint64_t hundredths)
{
    return hundredths * 182065 / 1000000;
}

static void update_clock(void)
{
    clock_t now = clock();
    if (now == last_clock) return;
    last_clock = now;
    uint32_t ticks = ticks_of(now);
    if (ticks == last_ticks) return;
    waiting_ticks += ticks - last_ticks;
    if (waiting_ticks > 4) waiting_ticks = 4;
    last_ticks = ticks;
    ticks = (ticks_at_start + ticks) % 0x1800B0;    // one day
    write16(BDA, BDA_TICKS, ticks & 0xFFFF);
    write16(BDA, BDA_TICKS + 2, ticks >> 16);
}

// ---- Keyboard ----

static unsigned waiting_key;
static int      has_key = 0;
static int      reads_keys = 0;     // the program looks at single keys

int key_waiting(unsigned *key)
{
    reads_keys = 1;
    if (!has_key && key_ready()) {
        waiting_key = key_read();
        has_key = 1;
    }
    *key = has_key ? waiting_key : 0;
    return has_key;
}

void key_take(void)
{
    has_key = 0;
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
    break_stack = cpu.r[SP];
    cpu_push(cpu_flags());
    cpu_push(BIOS_SEGMENT);
    cpu_push(STUB(CALL_BREAK_END));
    cpu.ip    = read16(0, 0x23 * 4);
    cpu.s[CS] = vector_segment(0x23);
    return 1;
}

static int break_end(void)
{
    if (cpu.r[SP] != break_stack && cpu.carry) return end_program(EXIT_BREAK);
    cpu.r[SP] = break_stack;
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
    update_clock();
    check_break();
    if (cpu.hold || !cpu.interrupt) return;
    if (waiting_ticks > 0) {
        waiting_ticks--;
        cpu.halted = 0;
        if (is_hooked(0x08) || is_hooked(0x1C)) cpu_interrupt(0x08);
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
            cpu.r[AX] = key;
            break;
        case 0x01:                          // is there one?
        case 0x11:
            set_zero(!key_waiting(&key));
            if (key) cpu.r[AX] = key;
            break;
        case 0x02:                          // Shift, Ctrl, Alt
        case 0x12:
            AL = 0;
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
            cpu.r[DX] = read16(BDA, BDA_TICKS);
            cpu.r[CX] = read16(BDA, BDA_TICKS + 2);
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
    char s[5];
    s[digits] = 0;
    while (digits-- > 0) {
        s[digits] = "0123456789ABCDEF"[value & 15];
        value >>= 4;
    }
    out_err(s);
}

// Error in the program that it does not handle itself
[[noreturn]] static void fatal(const char *text, unsigned segment,
                               unsigned offset)
{
    video_leave();
    out_err("\r\nx86: ");
    out_err(text);
    out_err(" ");
    out_hex(segment, 4);
    out_err(":");
    out_hex(offset, 4);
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
    if (!is_hooked(6) && (op == 0x0F || (op >= 0x64 && op <= 0x67)))
        fatal(_("The program needs an 80286 or 80386, instruction at"),
              cpu.s[CS], cpu.ip);
    if (!is_hooked(6))
        fatal(_("Unknown instruction at"), cpu.s[CS], cpu.ip);
    cpu_interrupt(6);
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
    cpu.s[CS] = vector_segment(0x21);
}

int cpu_call(int nr)
{
    switch (nr) {
        case 0x00:
            fatal(_("Division by zero at"), read16(cpu.s[SS], cpu.r[SP] + 2),
                  read16(cpu.s[SS], cpu.r[SP]));
        case 0x08:                          // clock
            cpu_interrupt(0x1C);
            break;
        case 0x10: video_interrupt();       break;
        case 0x11: cpu.r[AX] = 0x0020;      break;  // equipment: color screen
        case 0x12: cpu.r[AX] = 640;         break;  // memory in KB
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
            cpu.r[AX] = 0x0C02;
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
            if (cpu.r[AX] == 0x1213)                // character in upper case
                AL = upper(read8(cpu.s[SS], cpu.r[SP] + 6));
            break;
        case 0x33: cpu.r[AX] = 0;           break;  // no mouse
        case CALL_BREAK_END: return break_end();
        case CALL_CPM: cpm_call();          break;
    }
    return 0;
}

// ---- Ports ----

unsigned cpu_in(unsigned port)
{
    static unsigned changing = 0;
    changing++;
    switch (port) {
        case 0x40: return changing * 7 & 0xFF;      // counts down all the time
        case 0x61: return changing << 4 & 0x10;     // memory refresh
        // Programs wait for the electron beam of the graphics card
        case 0x3BA:
        case 0x3DA: return changing & 1 ? 0x09 : 0x00;
        default:   return video_in(port);
    }
}

void cpu_out(unsigned port, unsigned value)
{
    video_out(port, value);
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
    write16(BDA, 0x1A, 0x1E);               // keyboard buffer is empty
    write16(BDA, 0x1C, 0x1E);
    write16(BDA, 0x80, 0x1E);
    write16(BDA, 0x82, 0x3E);
    video_init();

    bdos_call(0x2A, (uint64_t)&t);
    ticks_at_start = ticks_of(((t.hour * 60 + t.minute) * 60 + t.second) * 100
                              + t.hundredth);
    write16(BDA, BDA_TICKS, ticks_at_start & 0xFFFF);
    write16(BDA, BDA_TICKS + 2, ticks_at_start >> 16);
}
