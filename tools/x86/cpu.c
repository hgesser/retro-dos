// Retro-DOS
// cpu.c: executes x86 instructions one after the other
//
// Behaves like an 80386 in real mode. The usual instructions with 16 bits are in
// cpu_run(). If the prefix 66h demands 32 bits, wide_instruction() is asked
// first. Without a coprocessor, its instructions do nothing

#include "cpu.h"

struct cpu cpu;
uint8_t mem[MEMORY_SIZE];

#define R(n) cpu.r[n]
#define S(n) cpu.s[n]

// ---- Flags ----

unsigned cpu_flags(void)
{
    return 0x0002 | cpu.top_flags | cpu.carry
         | (__builtin_popcount(cpu.parity) & 1 ? 0 : 0x004)
         | cpu.aux << 4 | (cpu.zero ? 0 : FLAG_ZERO) | cpu.sign << 7
         | cpu.trap << 8 | cpu.interrupt << 9 | cpu.direction << 10
         | cpu.overflow << 11;
}

static void set_low_flags(unsigned f)       // the part that SAHF loads
{
    cpu.carry  = f & 1;
    cpu.parity = f & 0x004 ? 0 : 1;
    cpu.aux    = f >> 4 & 1;
    cpu.zero   = !(f & FLAG_ZERO);
    cpu.sign   = f >> 7 & 1;
}

void cpu_set_flags(unsigned f)
{
    set_low_flags(f);
    cpu.trap      = f >> 8 & 1;
    cpu.interrupt = f >> 9 & 1;
    cpu.direction = f >> 10 & 1;
    cpu.overflow  = f >> 11 & 1;
    cpu.top_flags = f & 0x7000;
}

static inline void set_result(unsigned r, int bits)
{
    if (bits == 8) r = (uint8_t)r;
    cpu.zero   = bits == 32 ? r | r >> 16 : r;
    cpu.parity = r;
    cpu.sign   = r >> (bits - 1) & 1;
}

// ---- Stack and interrupts ----

void cpu_push(unsigned value)
{
    R(SP) -= 2;
    write16(S(SS), R(SP), value);
}

unsigned cpu_pop(void)
{
    unsigned value = read16(S(SS), R(SP));
    R(SP) += 2;
    return value;
}

static void push32(uint32_t value)
{
    R(SP) -= 4;
    write32(S(SS), R(SP), value);
}

static uint32_t pop32(void)
{
    uint32_t value = read32(S(SS), R(SP));
    R(SP) += 4;
    return value;
}

static void push(int bits, uint32_t value)
{
    if (bits == 32) push32(value);
    else            cpu_push(value);
}

static uint32_t pop(int bits)
{
    return bits == 32 ? pop32() : cpu_pop();
}

void cpu_interrupt(int nr)
{
    cpu_push(cpu_flags());
    cpu_push(S(CS));
    cpu_push(cpu.ip);
    cpu.interrupt = cpu.trap = cpu.halted = 0;
    cpu.ip = read16(0, nr * 4);
    S(CS)  = read16(0, nr * 4 + 2);
}

// ---- Fetching instructions ----

static inline unsigned fetch8(void)
{
    return *address(S(CS), cpu.ip++);
}

static inline unsigned fetch16(void)
{
    unsigned value = read16(S(CS), cpu.ip);
    cpu.ip += 2;
    return value;
}

static inline unsigned fetch_signed(void)       // 8 bits, extended to 16
{
    return (uint16_t)(int8_t)fetch8();
}

static uint32_t fetch32(void)
{
    uint32_t value = fetch16();
    return value | (uint32_t)fetch16() << 16;
}

static uint32_t fetch(int bits)
{
    return bits == 8 ? fetch8() : bits == 16 ? fetch16() : fetch32();
}

// The byte after many instructions names a register and an operand which is in
// a register or in memory
static unsigned modrm;
static unsigned op_segment, op_offset;          // if it is in memory
static int override;                            // segment prefix, -1 = none
static int address32;                           // prefix 67h: 32-bit addresses

#define MODRM_REG (modrm >> 3 & 7)
#define IN_REGISTER (modrm >= 0xC0)

static inline unsigned data_segment(void)
{
    return S(override >= 0 ? override : DS);
}

// With 32 bits every register can hold an address, plus another one times 1, 2,
// 4 or 8. As there is no protected mode, a segment still ends after 64 KB
static __attribute__((noinline)) void fetch_address32(void)
{
    unsigned base = modrm & 7, segment = DS, scaled = 4, factor = 0;
    uint32_t a = 0;
    if (base == 4) {                            // one more byte
        unsigned sib = fetch8();
        base   = sib & 7;
        scaled = sib >> 3 & 7;                  // 4 = none
        factor = sib >> 6;
    }
    if (base == 5 && modrm < 0x40) {
        a = fetch32();
    } else {
        a = get32(base);
        if (base == SP || base == BP) segment = SS;
    }
    if (scaled != 4) a += get32(scaled) << factor;
    if (modrm >= 0x80)      a += fetch32();
    else if (modrm >= 0x40) a += (int8_t)fetch8();
    op_offset  = a;
    op_segment = S(override >= 0 ? override : (int)segment);
}

static inline void fetch_modrm(void)
{
    modrm = fetch8();
    if (IN_REGISTER) return;
    if (__builtin_expect(address32, 0)) {
        fetch_address32();
        return;
    }

    int segment = DS;
    unsigned a = 0;
    switch (modrm & 7) {
        case 0: a = R(BX) + R(SI);                  break;
        case 1: a = R(BX) + R(DI);                  break;
        case 2: a = R(BP) + R(SI);  segment = SS;   break;
        case 3: a = R(BP) + R(DI);  segment = SS;   break;
        case 4: a = R(SI);                          break;
        case 5: a = R(DI);                          break;
        case 6:
            if (modrm < 0x40) {
                a = fetch16();
            } else {
                a = R(BP);
                segment = SS;
            }
            break;
        case 7: a = R(BX);                          break;
    }
    if (modrm >= 0x80)      a += fetch16();
    else if (modrm >= 0x40) a += fetch_signed();
    op_offset  = a & 0xFFFF;
    op_segment = S(override >= 0 ? override : segment);
}

static inline unsigned get_op(int bits)
{
    if (bits == 8)
        return IN_REGISTER ? *reg8(modrm & 7) : read8(op_segment, op_offset);
    if (bits == 32)
        return IN_REGISTER ? get32(modrm & 7) : read32(op_segment, op_offset);
    return IN_REGISTER ? R(modrm & 7) : read16(op_segment, op_offset);
}

static inline void set_op(int bits, unsigned value)
{
    if (bits == 8) {
        if (IN_REGISTER) *reg8(modrm & 7) = value;
        else             write8(op_segment, op_offset, value);
    } else if (bits == 32) {
        if (IN_REGISTER) set32(modrm & 7, value);
        else             write32(op_segment, op_offset, value);
    } else {
        if (IN_REGISTER) R(modrm & 7) = value;
        else             write16(op_segment, op_offset, value);
    }
}

static inline unsigned get_reg(int bits)
{
    return bits == 8 ? *reg8(MODRM_REG)
         : bits == 32 ? get32(MODRM_REG) : R(MODRM_REG);
}

static inline void set_reg(int bits, unsigned value)
{
    if (bits == 8)       *reg8(MODRM_REG) = value;
    else if (bits == 32) set32(MODRM_REG, value);
    else                 R(MODRM_REG) = value;
}

// ---- Arithmetic ----

static inline unsigned add(unsigned a, unsigned b, unsigned carry, int bits)
{
    unsigned r = a + b + carry;
    cpu.carry    = bits == 32 ? ((uint64_t)a + b + carry) >> 32
                              : r >> bits & 1;
    cpu.aux      = (a ^ b ^ r) >> 4 & 1;
    cpu.overflow = ((a ^ r) & (b ^ r)) >> (bits - 1) & 1;
    set_result(r, bits);
    return r;
}

static inline unsigned subtract(unsigned a, unsigned b, unsigned carry, int bits)
{
    unsigned r = a - b - carry;
    cpu.carry    = bits == 32 ? (uint64_t)b + carry > a : r >> bits & 1;
    cpu.aux      = (a ^ b ^ r) >> 4 & 1;
    cpu.overflow = ((a ^ b) & (a ^ r)) >> (bits - 1) & 1;
    set_result(r, bits);
    return r;
}

static inline unsigned logic(unsigned r, int bits)
{
    cpu.carry = cpu.aux = cpu.overflow = 0;
    set_result(r, bits);
    return r;
}

// The eight basic operations, 7 = CMP only changes the flags
static inline unsigned calculate(int nr, unsigned a, unsigned b, int bits)
{
    switch (nr) {
        case 0:  return add(a, b, 0, bits);
        case 1:  return logic(a | b, bits);
        case 2:  return add(a, b, cpu.carry, bits);
        case 3:  return subtract(a, b, cpu.carry, bits);
        case 4:  return logic(a & b, bits);
        case 6:  return logic(a ^ b, bits);
        default: return subtract(a, b, 0, bits);
    }
}

static inline unsigned increment(unsigned a, int by, int bits)
{
    unsigned carry = cpu.carry;             // does not change
    unsigned r = by > 0 ? add(a, 1, 0, bits) : subtract(a, 1, 0, bits);
    cpu.carry = carry;
    return r;
}

static unsigned shift(int nr, uint64_t a, unsigned count, int bits)
{
    unsigned top = bits - 1;
    uint64_t mask = (1ull << bits) - 1, r = a;

    count &= 31;
    if (count == 0) return a;
    switch (nr) {
        case 0:                             // ROL
            count &= top;
            r = (a << count | a >> (bits - count)) & mask;
            cpu.carry    = r & 1;
            cpu.overflow = (r >> top & 1) ^ cpu.carry;
            return r;
        case 1:                             // ROR
            count &= top;
            r = (a >> count | a << (bits - count)) & mask;
            cpu.carry    = r >> top & 1;
            cpu.overflow = (r >> top ^ r >> (top - 1)) & 1;
            return r;
        case 2:                             // RCL
            for (count %= bits + 1; count > 0; count--) {
                unsigned out = r >> top & 1;
                r = (r << 1 | cpu.carry) & mask;
                cpu.carry = out;
            }
            cpu.overflow = (r >> top & 1) ^ cpu.carry;
            return r;
        case 3:                             // RCR
            for (count %= bits + 1; count > 0; count--) {
                unsigned out = r & 1;
                r = r >> 1 | (uint64_t)cpu.carry << top;
                cpu.carry = out;
            }
            cpu.overflow = (r >> top ^ r >> (top - 1)) & 1;
            return r;
        case 5:                             // SHR
            r = a >> count;
            cpu.carry    = a >> (count - 1) & 1;
            cpu.overflow = a >> top & 1;
            break;
        case 7: {                           // SAR
            int64_t value = bits == 8 ? (int8_t)a
                          : bits == 16 ? (int16_t)a : (int32_t)a;
            r = (uint64_t)(value >> count) & mask;
            cpu.carry    = value >> (count - 1) & 1;
            cpu.overflow = 0;
            break;
        }
        default: {                          // SHL, also as number 6
            uint64_t wide = a << count;
            r = wide & mask;
            cpu.carry    = wide >> bits & 1;
            cpu.overflow = (r >> top & 1) ^ cpu.carry;
        }
    }
    cpu.aux = 0;
    set_result(r, bits);
    return r;
}

static inline int64_t extend(uint64_t value, int bits)
{
    return bits == 8 ? (int8_t)value : bits == 16 ? (int16_t)value
                                                  : (int32_t)value;
}

static unsigned multiply_signed(unsigned a, unsigned b, int bits)
{
    int64_t r = extend(a, bits) * extend(b, bits);
    cpu.carry = cpu.overflow = r != extend(r, bits);
    set_result(bits == 16 ? (uint16_t)r : (uint32_t)r, bits);
    return r;
}

static uint16_t instruction;            // for errors: where does it begin?

static void divide_error(void)
{
    cpu.ip = instruction;
    cpu_interrupt(0);
}

// Second half of the instructions F6h (8 bits) and F7h (16 or 32 bits)
static void multiply_divide(int nr, unsigned op, int bits)
{
    // Result of MUL and what DIV divides: AX, DX:AX or EDX:EAX
    uint64_t wide = bits == 32 ? get32(AX) | (uint64_t)get32(DX) << 32
                  : bits == 16 ? R(AX) | (uint64_t)R(DX) << 16 : R(AX);
    uint64_t low, up;

    if (nr < 6) {                           // MUL, IMUL
        uint64_t a = bits == 8 ? AL : bits == 16 ? R(AX) : get32(AX);
        wide = nr == 4 ? a * op
                       : (uint64_t)(extend(a, bits) * extend(op, bits));
        low = wide;
        up  = wide >> bits;
        cpu.overflow = nr == 4 ? (wide >> bits) != 0
                               : (int64_t)wide != extend(wide, bits);
        cpu.carry = cpu.overflow;
        set_result(bits == 8 ? wide & 0xFF
                   : bits == 16 ? wide & 0xFFFF : wide, bits);
    } else if (op == 0) {
        divide_error();
        return;
    } else if (nr == 6) {                   // DIV
        low = wide / op;
        up  = wide % op;
        if (low >> bits) {
            divide_error();
            return;
        }
    } else {                                // IDIV
        int64_t a = bits == 32 ? (int64_t)wide : extend(wide, bits * 2);
        int64_t b = extend(op, bits);
        if (b == -1 && a == INT64_MIN) {
            divide_error();
            return;
        }
        low = a / b;
        up  = a % b;
        if ((int64_t)low != extend(low, bits)) {
            divide_error();
            return;
        }
    }
    if (bits == 8) {
        AL = low;
        AH = up;
    } else if (bits == 16) {
        R(AX) = low;
        R(DX) = up;
    } else {
        set32(AX, low);
        set32(DX, up);
    }
}

// Numbers with decimal digits
static void decimal_adjust(int subtracting)     // DAA, DAS
{
    unsigned old = AL, carry = cpu.carry, sum = old;
    cpu.carry = 0;
    if ((old & 0x0F) > 9 || cpu.aux) {
        sum = subtracting ? old - 6 : old + 6;
        cpu.carry = carry | (sum >> 8 & 1);
        cpu.aux = 1;
    } else {
        cpu.aux = 0;
    }
    if (old > 0x99 || carry) {
        sum = subtracting ? sum - 0x60 : sum + 0x60;
        cpu.carry = 1;
    }
    AL = sum;
    set_result(AL, 8);
}

static void ascii_adjust(int by)                // AAA, AAS
{
    if ((AL & 0x0F) > 9 || cpu.aux) {
        R(AX) += by * 6;
        AH += by;
        cpu.aux = cpu.carry = 1;
    } else {
        cpu.aux = cpu.carry = 0;
    }
    AL &= 0x0F;
}

// ---- String instructions ----

enum { NO_REPEAT, WHILE_DIFFERENT, WHILE_EQUAL };   // prefixes F2h and F3h

// SI, DI and CX, or ESI, EDI and ECX with the prefix 67h
static inline uint32_t index_register(int nr)
{
    return address32 ? get32(nr) : R(nr);
}

static inline void advance(int nr, int by)
{
    if (address32) set32(nr, get32(nr) + by);
    else           R(nr) += by;
}

static inline uint32_t load(int bits, unsigned segment, unsigned offset)
{
    return bits == 8 ? read8(segment, offset)
         : bits == 16 ? read16(segment, offset) : read32(segment, offset);
}

static void store(int bits, unsigned segment, unsigned offset, uint32_t value)
{
    if (bits == 8)       write8(segment, offset, value);
    else if (bits == 16) write16(segment, offset, value);
    else                 write32(segment, offset, value);
}

static uint32_t port_in(int bits, unsigned port)
{
    uint32_t value = 0;
    for (int i = 0; i < bits; i += 8)
        value |= (uint32_t)(cpu_in(port + i / 8) & 0xFF) << i;
    return value;
}

static void port_out(int bits, unsigned port, uint32_t value)
{
    for (int i = 0; i < bits; i += 8)
        cpu_out(port + i / 8, value >> i & 0xFF);
}

static uint32_t accumulator(int bits)
{
    return bits == 8 ? AL : bits == 16 ? R(AX) : get32(AX);
}

static void set_accumulator(int bits, uint32_t value)
{
    if (bits == 8)       AL = value;
    else if (bits == 16) R(AX) = value;
    else                 set32(AX, value);
}

static void string_step(unsigned op, int bits)
{
    int step = cpu.direction ? -(bits / 8) : bits / 8;
    uint32_t value;

    switch (op & 0xFE) {
        case 0x6C:                              // INS
            value = port_in(bits, R(DX));
            break;
        case 0xAA:                              // STOS
        case 0xAE:                              // SCAS
            value = accumulator(bits);
            break;
        default:
            value = load(bits, data_segment(), index_register(SI));
            advance(SI, step);
    }
    switch (op & 0xFE) {
        case 0x6E:                              // OUTS
            port_out(bits, R(DX), value);
            return;
        case 0xAC:                              // LODS
            set_accumulator(bits, value);
            return;
        case 0xA6:                              // CMPS
        case 0xAE:                              // SCAS
            subtract(value, load(bits, S(ES), index_register(DI)), 0, bits);
            break;
        default:                                // MOVS, STOS, INS
            store(bits, S(ES), index_register(DI), value);
    }
    advance(DI, step);
}

static void string(unsigned op, int repeat, int bits)
{
    int compares = (op & 0xFE) == 0xA6 || (op & 0xFE) == 0xAE;

    if (repeat == NO_REPEAT) {
        string_step(op, bits);
        return;
    }
    while (index_register(CX) != 0) {
        string_step(op, bits);
        advance(CX, -1);
        if (compares && (cpu.zero == 0) != (repeat == WHILE_EQUAL)) break;
    }
}

// ---- Everything else that is a bit longer ----

static int condition(int nr)
{
    int r = 0;
    switch (nr >> 1) {
        case 0: r = cpu.overflow;                                   break;
        case 1: r = cpu.carry;                                      break;
        case 2: r = cpu.zero == 0;                                  break;
        case 3: r = cpu.carry || cpu.zero == 0;                     break;
        case 4: r = cpu.sign;                                       break;
        case 5: r = !(__builtin_popcount(cpu.parity) & 1);          break;
        case 6: r = cpu.sign != cpu.overflow;                       break;
        case 7: r = cpu.sign != cpu.overflow || cpu.zero == 0;      break;
    }
    return r ^ (nr & 1);
}

static void enter(int bits)
{
    unsigned size = fetch16(), depth = fetch8() & 31;
    unsigned pointer = R(BP);
    push(bits, get32(BP));
    uint32_t frame = cpu.high[SP] << 16 | R(SP);
    if (depth > 0) {
        while (--depth > 0) {
            pointer -= bits / 8;
            push(bits, load(bits, S(SS), pointer));
        }
        push(bits, frame);
    }
    if (bits == 32) set32(BP, frame);
    else            R(BP) = frame;
    R(SP) -= size;
}

static void far_jump(unsigned segment, unsigned offset, int call, int bits)
{
    if (call) {
        push(bits, S(CS));
        push(bits, cpu.ip);
    }
    S(CS)  = segment;
    cpu.ip = offset;
}

static void far_return(int bits, unsigned extra)
{
    cpu.ip = pop(bits);
    S(CS)  = pop(bits);
    R(SP) += extra;
}

// Instructions FEh and FFh, 0 = there is no such instruction
static int group_ff(int bits)
{
    unsigned nr = MODRM_REG, op;
    if (nr == 7 || (nr >= 2 && bits == 8)) return 0;
    if ((nr == 3 || nr == 5) && IN_REGISTER) return 0;
    op = get_op(bits);
    switch (nr) {
        case 0: set_op(bits, increment(op, 1, bits));       break;
        case 1: set_op(bits, increment(op, -1, bits));      break;
        case 2: push(bits, cpu.ip);
                cpu.ip = op;                                break;
        case 4: cpu.ip = op;                                break;
        case 3:
        case 5: far_jump(read16(op_segment, op_offset + bits / 8), op,
                         nr == 3, bits);                    break;
        case 6: push(bits, op);                             break;
    }
    return 1;
}

static void group_f6(int bits)
{
    unsigned nr = MODRM_REG, op = get_op(bits);
    switch (nr) {
        case 0:
        case 1: logic(op & fetch(bits), bits);                          break;
        case 2: set_op(bits, ~op);                                      break;
        case 3: set_op(bits, subtract(0, op, 0, bits));                 break;
        default: multiply_divide(nr, op, bits);
    }
}

static int bound(int bits)
{
    if (IN_REGISTER) return 0;
    int64_t value = extend(get_reg(bits), bits);
    if (value < extend(get_op(bits), bits)
        || value > extend(load(bits, op_segment, op_offset + bits / 8), bits)) {
        cpu.ip = instruction;
        cpu_interrupt(5);
    }
    return 1;
}

// LES, LDS and so on: segment and offset from memory
static int load_pointer(int segment, int bits)
{
    if (IN_REGISTER) return 0;
    unsigned value = read16(op_segment, op_offset + bits / 8);
    set_reg(bits, get_op(bits));
    S(segment) = value;
    cpu.hold = segment == SS;
    return 1;
}

// ---- Instructions that begin with 0Fh ----

// BT, BTS, BTR, BTC (0 to 3): test a bit, then set, clear or flip it
static void bit_test(int nr, uint32_t bit, int bits)
{
    uint32_t value = get_op(bits), mask = 1u << (bit & (bits - 1));
    cpu.carry = (value & mask) != 0;
    if (nr == 1) set_op(bits, value | mask);
    if (nr == 2) set_op(bits, value & ~mask);
    if (nr == 3) set_op(bits, value ^ mask);
}

// SHLD, SHRD: what comes in on one side is from a second register
static void shift_double(int right, unsigned count, int bits)
{
    uint64_t a = get_op(bits), b = get_reg(bits), r;
    count &= 31;
    if (count == 0) return;
    if (count > (unsigned)bits) count -= bits;      // undefined anyway
    if (right) {
        r = (b << bits | a) >> count;
        cpu.carry = a >> (count - 1) & 1;
    } else {
        r = (a << bits | b) << count >> bits;
        cpu.carry = a >> (bits - count) & 1;
    }
    cpu.overflow = (a ^ r) >> (bits - 1) & 1;
    cpu.aux = 0;
    if (bits == 16) r = (uint16_t)r;
    set_result(r, bits);
    set_op(bits, r);
}

// Tables for protected mode. Programs may read and set them, no more
static uint8_t tables[2][6];

static int system_instruction(void)             // 0F 01
{
    unsigned nr = MODRM_REG;
    if (nr < 4) {                               // SGDT, SIDT, LGDT, LIDT
        if (IN_REGISTER) return 0;
        for (int i = 0; i < 6; i++) {
            if (nr < 2) write8(op_segment, op_offset + i, tables[nr & 1][i]);
            else        tables[nr & 1][i] = read8(op_segment, op_offset + i);
        }
        return 1;
    }
    if (nr == 4) set_op(16, 0);                 // SMSW: real mode
    if (nr == 6 && get_op(16) & 1) cpu_protected();     // LMSW
    return nr == 4 || nr == 6;
}

static int extended_instruction(int bits)       // 0 = there is no such one
{
    unsigned op = fetch8(), value;
    int size = op & 1 ? 16 : 8;                 // for MOVZX, MOVSX

    if (op >= 0x80 && op <= 0x8F) {             // conditional jump
        value = fetch(bits);
        if (condition(op & 15)) cpu.ip += value;
        return 1;
    }
    switch (op) {
        case 0x06: return 1;                                // CLTS
        case 0xA0: case 0xA8:                               // PUSH FS, GS
            push(bits, S(op == 0xA0 ? FS : GS));
            return 1;
        case 0xA1: case 0xA9:
            S(op == 0xA1 ? FS : GS) = pop(bits);
            return 1;
    }

    fetch_modrm();
    if (op >= 0x90 && op <= 0x9F) {                         // SETcc
        set_op(8, condition(op & 15));
        return 1;
    }
    switch (op) {
        case 0x01: return system_instruction();
        case 0x20: case 0x21:                   // control and debug registers
            set32(modrm & 7, 0);
            return 1;
        case 0x22: case 0x23:
            if (op == 0x22 && MODRM_REG == 0 && get32(modrm & 7) & 1)
                cpu_protected();
            return 1;
        case 0xA3: case 0xAB: case 0xB3: case 0xBB:
            // The register may point to a bit far away
            value = get_reg(bits);
            op_offset += (extend(value, bits) >> (bits == 32 ? 5 : 4))
                         * (bits / 8);
            bit_test(op >> 3 & 3, value, bits);
            return 1;
        case 0xBA:
            if (MODRM_REG < 4) return 0;
            value = fetch8();
            bit_test(MODRM_REG - 4, value, bits);
            return 1;
        case 0xA4: case 0xAC:
            shift_double(op == 0xAC, fetch8(), bits);
            return 1;
        case 0xA5: case 0xAD:
            shift_double(op == 0xAD, CL, bits);
            return 1;
        case 0xAF:
            set_reg(bits, multiply_signed(get_reg(bits), get_op(bits), bits));
            return 1;
        case 0xB2: return load_pointer(SS, bits);
        case 0xB4: return load_pointer(FS, bits);
        case 0xB5: return load_pointer(GS, bits);
        case 0xB6: case 0xB7:                               // MOVZX
            set_reg(bits, get_op(size));
            return 1;
        case 0xBE: case 0xBF:                               // MOVSX
            set_reg(bits, extend(get_op(size), size));
            return 1;
        case 0xBC: case 0xBD:                               // BSF, BSR
            value = get_op(bits);
            cpu.zero = value != 0;
            if (value) set_reg(bits, op == 0xBC ? __builtin_ctz(value)
                                                : 31 - __builtin_clz(value));
            return 1;
    }
    return 0;
}

// ---- Instructions with 32 bits ----

// Those that work with 16 bits without the prefix 66h. 1 = done, -1 = there is
// no such instruction, 0 = the prefix has no meaning here
static __attribute__((noinline)) int wide_instruction(unsigned op, int repeat)
{
    uint32_t value;
    if (op < 0x40 && (op & 7) < 6 && (op & 1)) {            // ADD to CMP
        int nr = op >> 3;
        if ((op & 7) == 5) {
            value = calculate(nr, get32(AX), fetch32(), 32);
            if (nr != 7) set32(AX, value);
            return 1;
        }
        fetch_modrm();
        if (op & 2) {
            value = calculate(nr, get_reg(32), get_op(32), 32);
            if (nr != 7) set_reg(32, value);
        } else {
            value = calculate(nr, get_op(32), get_reg(32), 32);
            if (nr != 7) set_op(32, value);
        }
        return 1;
    }
    switch (op) {
        case 0x06: case 0x0E: case 0x16: case 0x1E:
            push32(S(op >> 3));
            return 1;
        case 0x07: case 0x17: case 0x1F:
            S(op >> 3) = pop32();
            cpu.hold = op == 0x17;
            return 1;
        case 0x0F:
            return extended_instruction(32) ? 1 : -1;
        case 0x40 ... 0x47:
            set32(op & 7, increment(get32(op & 7), 1, 32));
            return 1;
        case 0x48 ... 0x4F:
            set32(op & 7, increment(get32(op & 7), -1, 32));
            return 1;
        case 0x50 ... 0x57:
            push32(get32(op & 7));
            return 1;
        case 0x58 ... 0x5F:
            value = pop32();
            set32(op & 7, value);
            return 1;
        case 0x60:                                          // PUSHAD
            value = get32(SP);
            for (int i = 0; i < 8; i++) push32(i == SP ? value : get32(i));
            return 1;
        case 0x61:
            for (int i = 7; i >= 0; i--) {
                value = pop32();
                if (i != SP) set32(i, value);
            }
            return 1;
        case 0x62:
            fetch_modrm();
            return bound(32) ? 1 : -1;
        case 0x68: push32(fetch32());           return 1;
        case 0x6A: push32((int8_t)fetch8());    return 1;
        case 0x69: case 0x6B:
            fetch_modrm();
            value = get_op(32);
            set_reg(32, multiply_signed(value, op == 0x69 ? fetch32()
                                        : (uint32_t)(int8_t)fetch8(), 32));
            return 1;
        case 0x6D: case 0x6F: case 0xA5: case 0xA7:
        case 0xAB: case 0xAD: case 0xAF:
            string(op, repeat, 32);
            return 1;
        case 0x81: case 0x83:
            fetch_modrm();
            value = get_op(32);
            value = calculate(MODRM_REG, value, op == 0x81 ? fetch32()
                              : (uint32_t)(int8_t)fetch8(), 32);
            if (MODRM_REG != 7) set_op(32, value);
            return 1;
        case 0x85:
            fetch_modrm();
            logic(get_op(32) & get_reg(32), 32);
            return 1;
        case 0x87:
            fetch_modrm();
            value = get_op(32);
            set_op(32, get_reg(32));
            set_reg(32, value);
            return 1;
        case 0x89: fetch_modrm(); set_op(32, get_reg(32));  return 1;
        case 0x8B: fetch_modrm(); set_reg(32, get_op(32));  return 1;
        case 0x8C:                              // only registers get 32 bits
            fetch_modrm();
            if (MODRM_REG > GS) return -1;
            set_op(IN_REGISTER ? 32 : 16, S(MODRM_REG));
            return 1;
        case 0x8D:
            fetch_modrm();
            if (IN_REGISTER) return -1;
            set_reg(32, op_offset);
            return 1;
        case 0x8F:
            value = pop32();
            fetch_modrm();
            set_op(32, value);
            return 1;
        case 0x90 ... 0x97:
            value = get32(AX);
            set32(AX, get32(op & 7));
            set32(op & 7, value);
            return 1;
        case 0x98: set32(AX, (int16_t)R(AX));                       return 1;
        case 0x99: set32(DX, get32(AX) >> 31 ? 0xFFFFFFFF : 0);     return 1;
        case 0x9A: case 0xEA:
            value = fetch32();
            far_jump(fetch16(), value, op == 0x9A, 32);
            return 1;
        case 0x9C: push32(cpu_flags());         return 1;
        case 0x9D: cpu_set_flags(pop32());      return 1;
        case 0xA1:
            set32(AX, read32(data_segment(), fetch(address32 ? 32 : 16)));
            return 1;
        case 0xA3:
            write32(data_segment(), fetch(address32 ? 32 : 16), get32(AX));
            return 1;
        case 0xA9: logic(get32(AX) & fetch32(), 32);    return 1;
        case 0xB8 ... 0xBF:
            set32(op & 7, fetch32());
            return 1;
        case 0xC1:
            fetch_modrm();
            value = get_op(32);
            set_op(32, shift(MODRM_REG, value, fetch8(), 32));
            return 1;
        case 0xD1: case 0xD3:
            fetch_modrm();
            set_op(32, shift(MODRM_REG, get_op(32), op & 2 ? CL : 1, 32));
            return 1;
        case 0xC2:
            value = fetch16();
            cpu.ip = pop32();
            R(SP) += value;
            return 1;
        case 0xC3: cpu.ip = pop32();            return 1;
        case 0xC4: case 0xC5:
            fetch_modrm();
            return load_pointer(op == 0xC4 ? ES : DS, 32) ? 1 : -1;
        case 0xC7: fetch_modrm(); set_op(32, fetch32());    return 1;
        case 0xC8: enter(32);                   return 1;
        case 0xC9:
            R(SP) = R(BP);
            set32(BP, pop32());
            return 1;
        case 0xCA: far_return(32, fetch16());   return 1;
        case 0xCB: far_return(32, 0);           return 1;
        case 0xCF:
            far_return(32, 0);
            cpu_set_flags(pop32());
            return 1;
        case 0xE5: case 0xED:
            set32(AX, port_in(32, op == 0xE5 ? fetch8() : R(DX)));
            return 1;
        case 0xE7: case 0xEF:
            port_out(32, op == 0xE7 ? fetch8() : R(DX), get32(AX));
            return 1;
        case 0xE8:
            value = fetch32();
            push32(cpu.ip);
            cpu.ip += value;
            return 1;
        case 0xE9:
            value = fetch32();
            cpu.ip += value;
            return 1;
        case 0xF7: fetch_modrm(); group_f6(32); return 1;
        case 0xFF:
            fetch_modrm();
            return group_ff(32) ? 1 : -1;
    }
    return 0;
}

// ---- The main loop ----

#define BITS (op & 1 ? 16 : 8)
#define PLAIN_OFFSET fetch(address32 ? 32 : 16)

void cpu_run(int count)
{
    while (count-- > 0 && !cpu.halted) {
        uint16_t start = cpu.ip;
        int repeat = NO_REPEAT, wide = 0;
        unsigned op, value;
        int trap = cpu.trap;
        override = -1;
        address32 = 0;
        cpu.hold = 0;

    again:
        op = fetch8();
        if (__builtin_expect(wide, 0)) {
            instruction = start;
            int done = wide_instruction(op, repeat);
            if (done < 0) goto invalid;
            if (done) goto next;
        }
        switch (op) {
            // ADD, OR, ADC, SBB, AND, SUB, XOR, CMP in six forms each. Written
            // out with constants, so that the compiler can simplify them
#define FORMS(nr) \
            case nr * 8 + 0: \
                fetch_modrm(); \
                value = calculate(nr, get_op(8), get_reg(8), 8); \
                if (nr != 7) set_op(8, value); \
                break; \
            case nr * 8 + 1: \
                fetch_modrm(); \
                value = calculate(nr, get_op(16), get_reg(16), 16); \
                if (nr != 7) set_op(16, value); \
                break; \
            case nr * 8 + 2: \
                fetch_modrm(); \
                value = calculate(nr, get_reg(8), get_op(8), 8); \
                if (nr != 7) set_reg(8, value); \
                break; \
            case nr * 8 + 3: \
                fetch_modrm(); \
                value = calculate(nr, get_reg(16), get_op(16), 16); \
                if (nr != 7) set_reg(16, value); \
                break; \
            case nr * 8 + 4: \
                value = calculate(nr, AL, fetch8(), 8); \
                if (nr != 7) AL = value; \
                break; \
            case nr * 8 + 5: \
                value = calculate(nr, R(AX), fetch16(), 16); \
                if (nr != 7) R(AX) = value; \
                break;
            FORMS(0) FORMS(1) FORMS(2) FORMS(3)
            FORMS(4) FORMS(5) FORMS(6) FORMS(7)

            case 0x06: case 0x0E: case 0x16: case 0x1E:     // PUSH segment
                cpu_push(S(op >> 3));
                break;
            case 0x07: case 0x17: case 0x1F:                // POP segment
                S(op >> 3) = cpu_pop();
                cpu.hold = op == 0x17;
                break;

            case 0x26: case 0x2E: case 0x36: case 0x3E:     // segment prefix
                override = op >> 3 & 3;
                goto again;
            case 0x64: case 0x65:
                override = op == 0x64 ? FS : GS;
                goto again;
            case 0x66: wide = 1;            goto again;
            case 0x67: address32 = 1;       goto again;
            case 0x27: decimal_adjust(0);   break;
            case 0x2F: decimal_adjust(1);   break;
            case 0x37: ascii_adjust(1);     break;
            case 0x3F: ascii_adjust(-1);    break;

            case 0x40: case 0x41: case 0x42: case 0x43:
            case 0x44: case 0x45: case 0x46: case 0x47:
                R(op & 7) = increment(R(op & 7), 1, 16);
                break;
            case 0x48: case 0x49: case 0x4A: case 0x4B:
            case 0x4C: case 0x4D: case 0x4E: case 0x4F:
                R(op & 7) = increment(R(op & 7), -1, 16);
                break;
            case 0x50: case 0x51: case 0x52: case 0x53:
            case 0x54: case 0x55: case 0x56: case 0x57:
                cpu_push(R(op & 7));
                break;
            case 0x58: case 0x59: case 0x5A: case 0x5B:
            case 0x5C: case 0x5D: case 0x5E: case 0x5F:
                value = cpu_pop();
                R(op & 7) = value;
                break;

            // Added with the 80186
            case 0x60:                                      // PUSHA
                value = R(SP);
                for (int i = 0; i < 8; i++)
                    cpu_push(i == SP ? value : R(i));
                break;
            case 0x61:                                      // POPA
                for (int i = 7; i >= 0; i--) {
                    value = cpu_pop();
                    if (i != SP) R(i) = value;
                }
                break;
            case 0x62:                                      // BOUND
                fetch_modrm();
                instruction = start;
                if (!bound(16)) goto invalid;
                break;
            case 0x68: cpu_push(fetch16());         break;
            case 0x6A: cpu_push(fetch_signed());    break;
            case 0x69:                                      // IMUL
                fetch_modrm();
                value = get_op(16);
                set_reg(16, multiply_signed(value, fetch16(), 16));
                break;
            case 0x6B:
                fetch_modrm();
                value = get_op(16);
                set_reg(16, multiply_signed(value, fetch_signed(), 16));
                break;
            case 0x6C: case 0x6D: case 0x6E: case 0x6F:
            case 0xA4: case 0xA5: case 0xA6: case 0xA7:
            case 0xAA: case 0xAB: case 0xAC: case 0xAD:
            case 0xAE: case 0xAF:
                string(op, repeat, BITS);
                break;
            case 0xC0: case 0xC1:                           // shift by n
                fetch_modrm();
                value = get_op(BITS);
                set_op(BITS, shift(MODRM_REG, value, fetch8(), BITS));
                break;
            case 0xC8: enter(16);                   break;
            case 0xC9:                                      // LEAVE
                R(SP) = R(BP);
                R(BP) = cpu_pop();
                break;

            case 0x70: case 0x71: case 0x72: case 0x73:
            case 0x74: case 0x75: case 0x76: case 0x77:
            case 0x78: case 0x79: case 0x7A: case 0x7B:
            case 0x7C: case 0x7D: case 0x7E: case 0x7F:
                value = fetch_signed();
                if (condition(op & 15)) cpu.ip += value;
                break;

            case 0x80: case 0x81: case 0x82: case 0x83:
                fetch_modrm();
                if (op & 1) {
                    value = get_op(16);
                    value = calculate(MODRM_REG, value, op == 0x81
                                      ? fetch16() : fetch_signed(), 16);
                    if (MODRM_REG != 7) set_op(16, value);
                } else {
                    value = get_op(8);
                    value = calculate(MODRM_REG, value, fetch8(), 8);
                    if (MODRM_REG != 7) set_op(8, value);
                }
                break;
            case 0x84: case 0x85:                           // TEST
                fetch_modrm();
                logic(get_op(BITS) & get_reg(BITS), BITS);
                break;
            case 0x86: case 0x87:                           // XCHG
                fetch_modrm();
                value = get_op(BITS);
                set_op(BITS, get_reg(BITS));
                set_reg(BITS, value);
                break;
            case 0x88: fetch_modrm(); set_op(8, get_reg(8));    break;
            case 0x89: fetch_modrm(); set_op(16, get_reg(16));  break;
            case 0x8A: fetch_modrm(); set_reg(8, get_op(8));    break;
            case 0x8B: fetch_modrm(); set_reg(16, get_op(16));  break;
            case 0x8C:                                      // MOV from segment
                fetch_modrm();
                if (MODRM_REG > GS) goto invalid;
                set_op(16, S(MODRM_REG));
                break;
            case 0x8D:                                      // LEA
                fetch_modrm();
                if (IN_REGISTER) goto invalid;
                set_reg(16, op_offset);
                break;
            case 0x8E:                                      // MOV to segment
                fetch_modrm();
                if (MODRM_REG == CS || MODRM_REG > GS) goto invalid;
                S(MODRM_REG) = get_op(16);
                cpu.hold = MODRM_REG == SS;
                break;
            case 0x8F:                                      // POP
                value = cpu_pop();
                fetch_modrm();
                set_op(16, value);
                break;

            case 0x90: case 0x91: case 0x92: case 0x93:     // XCHG, NOP
            case 0x94: case 0x95: case 0x96: case 0x97:
                value = R(AX);
                R(AX) = R(op & 7);
                R(op & 7) = value;
                break;
            case 0x98: R(AX) = (int8_t)AL;                  break;  // CBW
            case 0x99: R(DX) = R(AX) & 0x8000 ? 0xFFFF : 0; break;  // CWD
            case 0x9A:                                      // CALL far
                value = fetch16();
                far_jump(fetch16(), value, 1, 16);
                // cs:ip on the stack must point behind the instruction, and it
                // does because both words have been fetched by now
                break;
            case 0x9B:                                              // WAIT
                break;
            case 0x9C: cpu_push(cpu_flags());               break;
            case 0x9D: cpu_set_flags(cpu_pop());            break;
            case 0x9E: set_low_flags(AH);                   break;
            case 0x9F: AH = cpu_flags();                    break;

            case 0xA0: AL = read8(data_segment(), PLAIN_OFFSET);          break;
            case 0xA1: R(AX) = read16(data_segment(), PLAIN_OFFSET);      break;
            case 0xA2: write8(data_segment(), PLAIN_OFFSET, AL);          break;
            case 0xA3: write16(data_segment(), PLAIN_OFFSET, R(AX));      break;
            case 0xA8: logic(AL & fetch8(), 8);             break;
            case 0xA9: logic(R(AX) & fetch16(), 16);        break;

            case 0xB0: case 0xB1: case 0xB2: case 0xB3:
            case 0xB4: case 0xB5: case 0xB6: case 0xB7:
                *reg8(op & 7) = fetch8();
                break;
            case 0xB8: case 0xB9: case 0xBA: case 0xBB:
            case 0xBC: case 0xBD: case 0xBE: case 0xBF:
                R(op & 7) = fetch16();
                break;

            case 0xC2:                                      // RET
                value = fetch16();
                cpu.ip = cpu_pop();
                R(SP) += value;
                break;
            case 0xC3: cpu.ip = cpu_pop();                  break;
            case 0xC4: case 0xC5:                           // LES, LDS
                fetch_modrm();
                if (!load_pointer(op == 0xC4 ? ES : DS, 16)) goto invalid;
                break;
            case 0xC6: fetch_modrm(); set_op(8, fetch8());      break;
            case 0xC7: fetch_modrm(); set_op(16, fetch16());    break;
            case 0xCA: case 0xCB:                           // RET far
                value = op == 0xCA ? fetch16() : 0;
                cpu.ip = cpu_pop();
                S(CS)  = cpu_pop();
                R(SP) += value;
                break;
            case 0xCC: cpu_interrupt(3);                    break;
            case 0xCD: value = fetch8(); cpu_interrupt(value);  break;
            case 0xCE: if (cpu.overflow) cpu_interrupt(4);  break;
            case 0xCF:                                      // IRET
                cpu.ip = cpu_pop();
                S(CS)  = cpu_pop();
                cpu_set_flags(cpu_pop());
                break;

            case 0xD0: case 0xD1: case 0xD2: case 0xD3:     // shift by 1 or CL
                fetch_modrm();
                set_op(BITS, shift(MODRM_REG, get_op(BITS),
                                   op & 2 ? CL : 1, BITS));
                break;
            case 0xD4:                                      // AAM
                value = fetch8();
                if (value == 0) {
                    instruction = start;
                    divide_error();
                    break;
                }
                AH = AL / value;
                AL = AL % value;
                logic(AL, 8);
                break;
            case 0xD5:                                      // AAD
                R(AX) = (uint8_t)(AL + AH * fetch8());
                logic(AL, 8);
                break;
            case 0xD6: AL = cpu.carry ? 0xFF : 0;           break;  // SALC
            case 0xD7:                                      // XLAT
                AL = read8(data_segment(), index_register(BX) + AL);
                break;
            case 0xD8: case 0xD9: case 0xDA: case 0xDB:     // coprocessor
            case 0xDC: case 0xDD: case 0xDE: case 0xDF:
                fetch_modrm();
                break;

            case 0xE0: case 0xE1: case 0xE2:                // LOOPNE/E, LOOP
                value = fetch_signed();
                advance(CX, -1);
                if (index_register(CX) != 0 && (op == 0xE2 || (cpu.zero == 0) == (op & 1)))
                    cpu.ip += value;
                break;
            case 0xE3:                                      // JCXZ
                value = fetch_signed();
                if (index_register(CX) == 0) cpu.ip += value;
                break;
            case 0xE4: case 0xE5: case 0xEC: case 0xED:     // IN
                value = op < 0xE8 ? fetch8() : R(DX);
                AL = cpu_in(value);
                if (op & 1) AH = cpu_in(value + 1);
                break;
            case 0xE6: case 0xE7: case 0xEE: case 0xEF:     // OUT
                value = op < 0xE8 ? fetch8() : R(DX);
                cpu_out(value, AL);
                if (op & 1) cpu_out(value + 1, AH);
                break;
            case 0xE8:                                      // CALL
                value = fetch16();
                cpu_push(cpu.ip);
                cpu.ip += value;
                break;
            case 0xE9: value = fetch16();      cpu.ip += value;     break;
            case 0xEB: value = fetch_signed(); cpu.ip += value;     break;
            case 0xEA:                                      // JMP far
                value = fetch16();
                far_jump(fetch16(), value, 0, 16);
                break;

            case 0xF0: goto again;                          // LOCK
            case 0xF1:                                      // see cpu.h
                if (S(CS) != BIOS_SEGMENT) goto invalid;
                if (cpu_call(fetch8())) return;
                break;
            case 0xF2: repeat = WHILE_DIFFERENT;    goto again;
            case 0xF3: repeat = WHILE_EQUAL;        goto again;
            case 0xF4: cpu.halted = 1;              break;
            case 0xF5: cpu.carry ^= 1;              break;
            case 0xF6: case 0xF7:
                fetch_modrm();
                instruction = start;
                group_f6(BITS);
                break;
            case 0xF8: cpu.carry = 0;               break;
            case 0xF9: cpu.carry = 1;               break;
            case 0xFA: cpu.interrupt = 0;           break;
            case 0xFB: cpu.interrupt = 1;           break;
            case 0xFC: cpu.direction = 0;           break;
            case 0xFD: cpu.direction = 1;           break;
            case 0xFE: case 0xFF:
                fetch_modrm();
                if (!group_ff(BITS)) goto invalid;
                break;

            case 0x0F:
                instruction = start;
                if (!extended_instruction(16)) goto invalid;
                break;

            default:
            invalid:
                cpu.ip = start;
                cpu_invalid();
        }
    next:
        if (__builtin_expect(trap, 0)) cpu_interrupt(1);
    }
}
