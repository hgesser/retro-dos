// Retro-DOS
// cpu.h: the processor of the x86 emulator, an 8086 with the additional
// instructions of the 80186. It knows neither DOS nor the BIOS

#pragma once
#include <stdint.h>

enum { AX, CX, DX, BX, SP, BP, SI, DI };
enum { ES, CS, SS, DS };

struct cpu {
    uint16_t r[8];
    uint16_t s[4];
    uint16_t ip;
    // Flags. The first three are kept as the result they are derived from
    uint16_t zero;              // 0 = zero flag is set
    uint8_t  parity;            // even number of bits = parity flag is set
    uint8_t  sign, carry, aux, overflow;    // 0 or 1
    uint8_t  direction, interrupt, trap;
    uint8_t  halted;            // HLT, waits for an interrupt
    uint8_t  hold;              // SS was just loaded, SP follows: no interrupt
};

extern struct cpu cpu;

// 1 MB, plus the part that can be reached with segment FFFFh. The processor
// itself wraps around to 0 there
#define MEMORY_SIZE 0x110000
extern uint8_t mem[MEMORY_SIZE];

#define FLAG_CARRY 0x001
#define FLAG_ZERO  0x040

// Our own part of the BIOS. For every interrupt there is a routine here which
// consists of the instruction F1h, the number and IRET
#define BIOS_SEGMENT 0xF000

// Execute about this many instructions. Returns earlier if cpu_call() wants it
// or after HLT
void cpu_run(int count);
void cpu_interrupt(int nr);     // as by the instruction INT
unsigned cpu_flags(void);
void cpu_set_flags(unsigned flags);
void cpu_push(unsigned value);
unsigned cpu_pop(void);

// ---- Supplied by the rest of the emulator ----

int  cpu_call(int nr);          // F1h in the BIOS segment, 1 = end cpu_run()
void cpu_invalid(void);         // unknown instruction, cs:ip points to it
unsigned cpu_in(unsigned port);
void cpu_out(unsigned port, unsigned value);

// ---- Access to memory ----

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
    return (uint8_t *)&cpu.r[nr & 3] + (nr >> 2);
}

#define AL (*reg8(0))
#define CL (*reg8(1))
#define DL (*reg8(2))
#define BL (*reg8(3))
#define AH (*reg8(4))
#define CH (*reg8(5))
#define DH (*reg8(6))
#define BH (*reg8(7))
