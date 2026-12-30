// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// cpu.h: the processor of the x86 emulator, an 80386 without paging. It knows
// neither DOS nor the BIOS

#pragma once
#include <stdint.h>

enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS, FS, GS };

union reg {
    uint32_t e;                 // EAX
    uint16_t x;                 // AX
    uint8_t  b[2];              // AL, AH
};

struct cpu {
    union reg r[8];
    uint16_t s[6];              // set with cpu_segment()
    uint32_t base[6];           // where these segments begin
    uint32_t ip;
    // Flags. The first three are kept as the result they are derived from
    uint32_t zero;              // 0 = zero flag is set
    uint8_t  parity;            // even number of bits = parity flag is set
    uint8_t  sign, carry, aux, overflow;    // 0 or 1
    uint8_t  direction, interrupt, trap;
    uint16_t top_flags;         // bits 12 to 14, they only keep their value
    uint8_t  halted;            // HLT, waits for an interrupt
    uint8_t  hold;              // SS was just loaded, SP follows: no interrupt
    // Protected mode
    uint8_t  protected;
    uint8_t  code32, stack32;   // CS and SS are segments with 32 bits
    uint8_t  fault;             // the instruction failed: number of the
    uint16_t error;             // exception and its error code
    // Real mode has 64 KB per segment and 1 MB in total
    uint32_t offset_mask, address_mask, ip_mask;
    // Shortcut for fetching instructions: CS:0 in our memory. From code_size on
    // it is not valid
    const uint8_t *code;
    uint32_t code_size;
};

extern struct cpu cpu;

// 1 MB, plus the part that can be reached with segment FFFFh. In real mode, the
// processor itself wraps around to 0 there
#define MEMORY_SIZE 0x110000
extern uint8_t mem[MEMORY_SIZE + 8];

// More memory for protected mode, the program sees it from this address on
#define EXTENDED 0x400000
extern uint8_t *cpu_extended;
extern uint32_t cpu_extended_size;

#define FLAG_CARRY 0x001
#define FLAG_ZERO  0x040

// Our own part of the BIOS. For every interrupt there is a routine here which
// consists of the instruction F1h, the number and IRET
#define BIOS_SEGMENT 0xF000

// Execute about this many instructions. Returns earlier if cpu_call() wants it
// or after HLT
void cpu_run(int count);
uint64_t cpu_executed(void);    // number of instructions so far
void cpu_interrupt(int nr);     // as by the instruction INT
unsigned cpu_flags(void);
void cpu_set_flags(unsigned flags);
void cpu_push(unsigned value);  // 16 bits
unsigned cpu_pop(void);
void cpu_push32(uint32_t value);
uint32_t cpu_pop32(void);
void cpu_mode(int protected);   // the segments stay as they are
// Load a segment register. In protected mode this may set cpu.fault
void cpu_segment(int nr, unsigned value);
// Memory at an address of a segment, in the current mode. If there is none,
// this sets cpu.fault and returns a place for 8 bytes
uint8_t *cpu_address(int segment, uint32_t offset);
extern uint8_t cpu_tables[2][6];    // GDT, IDT: size and address

// ---- Supplied by the rest of the emulator ----

int  cpu_call(int nr);          // F1h in the BIOS segment, 1 = end cpu_run()
void cpu_invalid(void);         // unknown instruction, cs:ip points to it
void cpu_protected(void);       // the program sets this mode in CR0
// The 8 bytes that describe a segment for protected mode, 0 = no such selector
const uint8_t *cpu_descriptor(unsigned selector);
void cpu_protected_interrupt(int nr);
void cpu_exception(int nr, unsigned error);     // cs:ip: the instruction
unsigned cpu_in(unsigned port);
void cpu_out(unsigned port, unsigned value);

// ---- Access to memory as in real mode ----

static inline uint8_t *address(unsigned segment, unsigned offset)
{
    return &mem[((segment << 4) + (offset & 0xFFFF)) & 0xFFFFF];
}

static inline unsigned read8(unsigned segment, unsigned offset)
{
    return *address(segment, offset);
}

static inline void write8(unsigned segment, unsigned offset, unsigned value)
{
    *address(segment, offset) = value;
}

// The second byte of a word may be at the start of the segment again
static inline unsigned read16(unsigned segment, unsigned offset)
{
    const uint8_t *p = address(segment, offset);
    if (__builtin_expect((offset & 0xFFFF) == 0xFFFF, 0))
        return p[0] | read8(segment, 0) << 8;
    return p[0] | p[1] << 8;
}

static inline void write16(unsigned segment, unsigned offset, unsigned value)
{
    uint8_t *p = address(segment, offset);
    p[0] = value;
    if (__builtin_expect((offset & 0xFFFF) == 0xFFFF, 0))
        write8(segment, 0, value >> 8);
    else
        p[1] = value >> 8;
}

// 8-bit registers: 0 to 3 = AL CL DL BL, 4 to 7 = AH CH DH BH
static inline uint8_t *reg8(unsigned nr)
{
    return &cpu.r[nr & 3].b[nr >> 2];
}

#define AL (*reg8(0))
#define CL (*reg8(1))
#define DL (*reg8(2))
#define BL (*reg8(3))
#define AH (*reg8(4))
#define CH (*reg8(5))
#define DH (*reg8(6))
#define BH (*reg8(7))
