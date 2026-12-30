// Retro-DOS
// cpu.c: executes x86 instructions one after the other
//
// Behaves like an 80186: PUSH SP stores the new value, shifts only use the
// lower 5 bits of the count, and the upper 4 flags are always set. Without a
// coprocessor, its instructions do nothing

#include "cpu.h"

struct cpu cpu;
uint8_t mem[MEMORY_SIZE];

#define R(n) cpu.r[n]
#define S(n) cpu.s[n]

// ---- Flags ----

unsigned cpu_flags(void)
{
    return 0xF002 | cpu.carry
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
}

static inline void set_result(unsigned r, int bits)
{
    if (bits == 8) r = (uint8_t)r;
    cpu.zero   = r;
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

// The byte after many instructions names a register and an operand which is in
// a register or in memory
static unsigned modrm;
static unsigned op_segment, op_offset;          // if it is in memory
static int override;                            // segment prefix, -1 = none

#define MODRM_REG (modrm >> 3 & 7)
#define IN_REGISTER (modrm >= 0xC0)

static inline unsigned data_segment(void)
{
    return S(override >= 0 ? override : DS);
}

static inline void fetch_modrm(void)
{
    modrm = fetch8();
    if (IN_REGISTER) return;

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
    return IN_REGISTER ? R(modrm & 7) : read16(op_segment, op_offset);
}

static inline void set_op(int bits, unsigned value)
{
    if (bits == 8) {
        if (IN_REGISTER) *reg8(modrm & 7) = value;
        else             write8(op_segment, op_offset, value);
    } else {
        if (IN_REGISTER) R(modrm & 7) = value;
        else             write16(op_segment, op_offset, value);
    }
}

static inline unsigned get_reg(int bits)
{
    return bits == 8 ? *reg8(MODRM_REG) : R(MODRM_REG);
}

static inline void set_reg(int bits, unsigned value)
{
    if (bits == 8) *reg8(MODRM_REG) = value;
    else           R(MODRM_REG) = value;
}

// ---- Arithmetic ----

static inline unsigned add(unsigned a, unsigned b, unsigned carry, int bits)
{
    unsigned r = a + b + carry;
    cpu.carry    = r >> bits & 1;
    cpu.aux      = (a ^ b ^ r) >> 4 & 1;
    cpu.overflow = ((a ^ r) & (b ^ r)) >> (bits - 1) & 1;
    set_result(r, bits);
    return r;
}

static inline unsigned subtract(unsigned a, unsigned b, unsigned carry, int bits)
{
    unsigned r = a - b - carry;
    cpu.carry    = r >> bits & 1;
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

static unsigned shift(int nr, unsigned a, unsigned count, int bits)
{
    unsigned top = bits - 1, mask = (1u << bits) - 1;
    unsigned r = a;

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
                r = r >> 1 | (unsigned)cpu.carry << top;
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
            int value = bits == 8 ? (int8_t)a : (int16_t)a;
            r = (unsigned)(value >> count) & mask;
            cpu.carry    = value >> (count - 1) & 1;
            cpu.overflow = 0;
            break;
        }
        default: {                          // SHL, also as number 6
            uint64_t wide = (uint64_t)a << count;
            r = wide & mask;
            cpu.carry    = wide >> bits & 1;
            cpu.overflow = (r >> top & 1) ^ cpu.carry;
        }
    }
    cpu.aux = 0;
    set_result(r, bits);
    return r;
}

static unsigned multiply_signed(unsigned a, unsigned b)
{
    int r = (int16_t)a * (int16_t)b;
    cpu.carry = cpu.overflow = r != (int16_t)r;
    set_result((uint16_t)r, 16);
    return r;
}

// Second half of the instructions F6h (8 bits) and F7h (16 bits)
static void multiply_divide(int nr, unsigned op, int bits)
{
    unsigned wide = R(AX);
    if (bits == 16) wide |= (unsigned)R(DX) << 16;

    if (nr < 6) {                           // MUL, IMUL
        unsigned r;
        if (bits == 8)
            r = nr == 4 ? AL * op : (unsigned)((int8_t)AL * (int8_t)op);
        else
            r = nr == 4 ? R(AX) * op : (unsigned)((int16_t)R(AX) * (int16_t)op);
        R(AX) = r;
        if (bits == 16) R(DX) = r >> 16;
        if (nr == 4)
            cpu.carry = r >> bits != 0;
        else
            cpu.carry = (int)r != (bits == 8 ? (int8_t)r : (int16_t)r);
        cpu.overflow = cpu.carry;
        set_result(bits == 8 ? r & 0xFF : r & 0xFFFF, bits);
        return;
    }

    unsigned quotient, rest;
    if (op == 0) {
        cpu_interrupt(0);
        return;
    }
    if (nr == 6) {                          // DIV
        quotient = wide / op;
        rest     = wide % op;
        if (quotient >> bits) {
            cpu_interrupt(0);
            return;
        }
    } else {                                // IDIV
        int64_t a = bits == 8 ? (int16_t)wide : (int32_t)wide;
        int64_t b = bits == 8 ? (int8_t)op : (int16_t)op;
        int64_t q = a / b;
        if (q != (bits == 8 ? (int8_t)q : (int16_t)q)) {
            cpu_interrupt(0);
            return;
        }
        quotient = q;
        rest     = a % b;
    }
    if (bits == 8) {
        AL = quotient;
        AH = rest;
    } else {
        R(AX) = quotient;
        R(DX) = rest;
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

static void string_step(unsigned op, int bits)
{
    int step = cpu.direction ? -(bits / 8) : bits / 8;
    unsigned value;

    switch (op & 0xFE) {
        case 0x6C:                              // INS
            value = cpu_in(R(DX));
            if (bits == 16) value |= cpu_in(R(DX) + 1) << 8;
            break;
        case 0xAA:                              // STOS
            value = R(AX);
            break;
        case 0xAE:                              // SCAS
            value = bits == 8 ? AL : R(AX);
            break;
        default:
            value = bits == 8 ? read8(data_segment(), R(SI))
                              : read16(data_segment(), R(SI));
            R(SI) += step;
    }
    switch (op & 0xFE) {
        case 0x6E:                              // OUTS
            cpu_out(R(DX), value & 0xFF);
            if (bits == 16) cpu_out(R(DX) + 1, value >> 8);
            return;
        case 0xAC:                              // LODS
            if (bits == 8) AL = value;
            else           R(AX) = value;
            return;
        case 0xA6:                              // CMPS
        case 0xAE:                              // SCAS
            subtract(value, bits == 8 ? read8(S(ES), R(DI))
                                      : read16(S(ES), R(DI)), 0, bits);
            break;
        default:                                // MOVS, STOS, INS
            if (bits == 8) write8(S(ES), R(DI), value);
            else           write16(S(ES), R(DI), value);
    }
    R(DI) += step;
}

static void string(unsigned op, int repeat)
{
    int bits = op & 1 ? 16 : 8;
    int compares = (op & 0xFE) == 0xA6 || (op & 0xFE) == 0xAE;

    if (repeat == NO_REPEAT) {
        string_step(op, bits);
        return;
    }
    while (R(CX) != 0) {
        string_step(op, bits);
        R(CX)--;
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

static void enter(void)
{
    unsigned size = fetch16(), depth = fetch8() & 31;
    cpu_push(R(BP));
    unsigned frame = R(SP);
    if (depth > 0) {
        while (--depth > 0) {
            R(BP) -= 2;
            cpu_push(read16(S(SS), R(BP)));
        }
        cpu_push(frame);
    }
    R(BP) = frame;
    R(SP) -= size;
}

static void far_jump(unsigned segment, unsigned offset, int call)
{
    if (call) {
        cpu_push(S(CS));
        cpu_push(cpu.ip);
    }
    S(CS)  = segment;
    cpu.ip = offset;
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
        case 2: cpu_push(cpu.ip);
                cpu.ip = op;                                break;
        case 3: far_jump(read16(op_segment, op_offset + 2), op, 1);  break;
        case 4: cpu.ip = op;                                break;
        case 5: far_jump(read16(op_segment, op_offset + 2), op, 0);  break;
        case 6: if (IN_REGISTER && (modrm & 7) == SP) op -= 2;
                cpu_push(op);                               break;
    }
    return 1;
}

static void group_f6(int bits)
{
    unsigned nr = MODRM_REG, op = get_op(bits);
    switch (nr) {
        case 0:
        case 1: logic(op & (bits == 8 ? fetch8() : fetch16()), bits);   break;
        case 2: set_op(bits, ~op);                                      break;
        case 3: set_op(bits, subtract(0, op, 0, bits));                 break;
        default: multiply_divide(nr, op, bits);
    }
}

// ---- The main loop ----

#define BITS (op & 1 ? 16 : 8)

void cpu_run(int count)
{
    while (count-- > 0 && !cpu.halted) {
        uint16_t start = cpu.ip;
        int repeat = NO_REPEAT;
        unsigned op, value;
        int trap = cpu.trap;
        override = -1;
        cpu.hold = 0;

    again:
        op = fetch8();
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
            case 0x54:                                      // PUSH SP
                cpu_push(R(SP) - 2);
                break;
            case 0x50: case 0x51: case 0x52: case 0x53:
            case 0x55: case 0x56: case 0x57:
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
                if (IN_REGISTER) goto invalid;
                value = get_reg(16);
                if ((int16_t)value < (int16_t)get_op(16)
                    || (int16_t)value > (int16_t)read16(op_segment,
                                                        op_offset + 2)) {
                    cpu.ip = start;
                    cpu_interrupt(5);
                }
                break;
            case 0x68: cpu_push(fetch16());         break;
            case 0x6A: cpu_push(fetch_signed());    break;
            case 0x69:                                      // IMUL
                fetch_modrm();
                value = get_op(16);
                set_reg(16, multiply_signed(value, fetch16()));
                break;
            case 0x6B:
                fetch_modrm();
                value = get_op(16);
                set_reg(16, multiply_signed(value, fetch_signed()));
                break;
            case 0x6C: case 0x6D: case 0x6E: case 0x6F:
            case 0xA4: case 0xA5: case 0xA6: case 0xA7:
            case 0xAA: case 0xAB: case 0xAC: case 0xAD:
            case 0xAE: case 0xAF:
                string(op, repeat);
                break;
            case 0xC0: case 0xC1:                           // shift by n
                fetch_modrm();
                value = get_op(BITS);
                set_op(BITS, shift(MODRM_REG, value, fetch8(), BITS));
                break;
            case 0xC8: enter();                     break;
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
                set_op(16, S(MODRM_REG & 3));
                break;
            case 0x8D:                                      // LEA
                fetch_modrm();
                if (IN_REGISTER) goto invalid;
                set_reg(16, op_offset);
                break;
            case 0x8E:                                      // MOV to segment
                fetch_modrm();
                if (MODRM_REG == CS || MODRM_REG > DS) goto invalid;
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
                far_jump(fetch16(), value, 1);
                // cs:ip on the stack must point behind the instruction, and it
                // does because both words have been fetched by now
                break;
            case 0x9B:                                              // WAIT
                break;
            case 0x9C: cpu_push(cpu_flags());               break;
            case 0x9D: cpu_set_flags(cpu_pop());            break;
            case 0x9E: set_low_flags(AH);                   break;
            case 0x9F: AH = cpu_flags();                    break;

            case 0xA0: AL = read8(data_segment(), fetch16());           break;
            case 0xA1: R(AX) = read16(data_segment(), fetch16());       break;
            case 0xA2: write8(data_segment(), fetch16(), AL);           break;
            case 0xA3: write16(data_segment(), fetch16(), R(AX));       break;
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
                if (IN_REGISTER) goto invalid;
                value = read16(op_segment, op_offset + 2);
                set_reg(16, get_op(16));
                S(op == 0xC4 ? ES : DS) = value;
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
                    cpu_interrupt(0);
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
            case 0xD7: AL = read8(data_segment(), R(BX) + AL);  break;  // XLAT
            case 0xD8: case 0xD9: case 0xDA: case 0xDB:     // coprocessor
            case 0xDC: case 0xDD: case 0xDE: case 0xDF:
                fetch_modrm();
                break;

            case 0xE0: case 0xE1: case 0xE2:                // LOOPNE/E, LOOP
                value = fetch_signed();
                R(CX)--;
                if (R(CX) != 0 && (op == 0xE2 || (cpu.zero == 0) == (op & 1)))
                    cpu.ip += value;
                break;
            case 0xE3:                                      // JCXZ
                value = fetch_signed();
                if (R(CX) == 0) cpu.ip += value;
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
                far_jump(fetch16(), value, 0);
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
            case 0xF6: fetch_modrm(); group_f6(8);  break;
            case 0xF7: fetch_modrm(); group_f6(16); break;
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

            default:
            invalid:
                cpu.ip = start;
                cpu_invalid();
        }
        if (__builtin_expect(trap, 0)) cpu_interrupt(1);
    }
}
