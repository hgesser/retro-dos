// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// dpmi.c: protected mode for programs with a DOS extender
//
// Such programs ask for a DPMI host with int 2Fh, function 1687h. Usually this is
// CWSDPMI, EMM386 or Windows, here we do it ourselves (version 0.9 of the
// interface). The host switches to protected mode and then offers int 31h: segments,
// memory above 1 MB, and calls of DOS, which still runs in real mode.
//
// When the program changes sides for a while, the state of the processor goes to
// levels[]. The other side returns to one of our routines in the BIOS segment
// (instruction F1h, see cpu.h), and the state comes back from there

#include <libintl.h>
#include <string.h>
#include "x86.h"

// ---- Our routines and stacks in the BIOS segment ----

// The same as STUB() for protected mode: this is where interrupts go that the
// program has not changed
#define PM_STUBS        0x600
// Other routines for protected mode, 4 bytes each
#define PM_SPECIAL      0xA00
enum { CALLBACK_END, HARDWARE_END, EXCEPTION_END, TO_REAL, SPECIALS };
#define PM_FAR_RETURN   0xB00

#define LEVELS          12
#define LEVEL_STACK     0x800
#define PM_STACK_TOP    0x9000          // of the first level, going down
#define REAL_STACK_TOP  0xF000

static int bits = 0;                    // of the program, 16 or 32. 0 = no
                                        // protected mode up to now

// ---- Descriptors ----

#define SELECTORS   2048
#define FIRST_FREE  16                  // the ones below are not given out
#define SELECTOR(i) ((i) << 3 | 7)      // from the local table, for programs
#define CODE        0xFB
#define DATA        0xF3
#define BIG         0x40                // segment with 32 bits, in byte 6

static uint8_t  table[SELECTORS][8];
static uint8_t  used[SELECTORS];
static unsigned host_code, host_stack;  // selectors for our routines

const uint8_t *cpu_descriptor(unsigned selector)
{
    // Some programs expect the variables of the BIOS here, too
    static const uint8_t bios_data[8] = { 0xFF, 0xFF, 0x00, 0x04, 0, DATA };
    unsigned i = selector >> 3;
    if (!(selector & 4)) return i == BDA >> 3 ? bios_data : 0;
    return i < SELECTORS && used[i] ? table[i] : 0;
}

static uint8_t *find(unsigned selector)
{
    return selector & 4 ? (uint8_t *)cpu_descriptor(selector) : 0;
}

static uint32_t get_base(const uint8_t *d)
{
    return d[2] | d[3] << 8 | d[4] << 16 | (uint32_t)d[7] << 24;
}

static void set_base(uint8_t *d, uint32_t base)
{
    d[2] = base;
    d[3] = base >> 8;
    d[4] = base >> 16;
    d[7] = base >> 24;
}

static void set_limit(uint8_t *d, uint32_t limit)
{
    d[6] &= 0x70;
    if (limit > 0xFFFFF) {                  // count in pages of 4 KB
        d[6] |= 0x80;
        limit >>= 12;
    }
    d[0] = limit;
    d[1] = limit >> 8;
    d[6] |= limit >> 16;
}

static unsigned new_selectors(unsigned count)       // 0 = no more
{
    unsigned found = 0;
    for (unsigned i = FIRST_FREE; i < SELECTORS; i++) {
        found = used[i] ? 0 : found + 1;
        if (count == 0 || found < count) continue;
        i -= count - 1;
        for (unsigned k = i; k < i + count; k++) {
            used[k] = 1;
            memset(table[k], 0, 8);
            table[k][5] = DATA;
        }
        return SELECTOR(i);
    }
    return 0;
}

static unsigned new_segment(uint32_t base, uint32_t limit, int type, int big)
{
    unsigned selector = new_selectors(1);
    uint8_t *d = find(selector);
    if (!d) return 0;
    set_base(d, base);
    set_limit(d, limit);
    d[5] = type;
    d[6] |= big;
    return selector;
}

// The processor keeps a copy of the descriptors in use
static void reload_segments(void)
{
    for (int i = ES; i <= GS; i++) cpu_segment(i, cpu.s[i]);
    cpu.fault = 0;
}

static void free_selector(unsigned selector)
{
    used[selector >> 3] = 0;
    for (int i = ES; i <= GS; i++)
        if (i != CS && i != SS && cpu.s[i] == selector) cpu_segment(i, 0);
}

// Function 0002h: always the same selector for a segment of real mode
static unsigned selector_of_segment(unsigned segment)
{
    static uint16_t known[64][2];
    static int count = 0;
    for (int i = 0; i < count; i++)
        if (known[i][0] == segment) return known[i][1];
    unsigned selector = new_segment(segment << 4, 0xFFFF, DATA, 0);
    if (selector && count < 64) {
        known[count][0] = segment;
        known[count++][1] = selector;
    }
    return selector;
}

// ---- Memory above 1 MB ----

#define PAGE   4096
#define BLOCKS 512

static struct block { uint32_t start, size; } blocks[BLOCKS];   // sorted
static int block_count = 0;

static uint32_t gap_start(int i)            // the gap before block i
{
    return i == 0 ? EXTENDED : blocks[i - 1].start + blocks[i - 1].size;
}

static uint32_t gap_size(int i)
{
    uint32_t end = i == block_count ? EXTENDED + cpu_extended_size
                                    : blocks[i].start;
    return end - gap_start(i);
}

static uint32_t largest_gap(void)
{
    uint32_t largest = 0;
    for (int i = 0; i <= block_count; i++)
        if (gap_size(i) > largest) largest = gap_size(i);
    return largest;
}

static uint32_t all_gaps(void)
{
    uint32_t sum = 0;
    for (int i = 0; i <= block_count; i++) sum += gap_size(i);
    return sum;
}

static uint32_t get_block(uint32_t size)            // 0 = no room
{
    if (size == 0 || size > cpu_extended_size || block_count == BLOCKS)
        return 0;
    size = (size + PAGE - 1) & -PAGE;
    for (int i = 0; i <= block_count; i++) {
        if (gap_size(i) < size) continue;
        uint32_t start = gap_start(i);
        memmove(&blocks[i + 1], &blocks[i],
                (block_count++ - i) * sizeof blocks[0]);
        blocks[i] = (struct block){ start, size };
        // Other hosts do so, and some programs rely on it
        memset(&cpu_extended[start - EXTENDED], 0, size);
        return start;
    }
    return 0;
}

static int find_block(uint32_t start)               // -1 = no such block
{
    for (int i = 0; i < block_count; i++)
        if (blocks[i].start == start) return i;
    return -1;
}

static void free_block(int i)
{
    memmove(&blocks[i], &blocks[i + 1],
            (--block_count - i) * sizeof blocks[0]);
}

// Returns the new start, 0 = no room
static uint32_t resize_block(int i, uint32_t size)
{
    struct block old = blocks[i];
    if (size == 0 || size > cpu_extended_size) return 0;
    size = (size + PAGE - 1) & -PAGE;
    if (size <= old.size + gap_size(i + 1)) {
        blocks[i].size = size;
        return old.start;
    }
    uint32_t start = get_block(size);
    if (!start) return 0;
    memcpy(&cpu_extended[start - EXTENDED], &cpu_extended[old.start - EXTENDED],
           old.size);
    free_block(find_block(old.start));
    return start;
}

static void get_extended_memory(void)
{
    for (uint32_t mb = 64; mb >= 4 && !cpu_extended; mb /= 2) {
        // A few bytes more, so that the last one can be read as a word, too
        cpu_extended = (uint8_t *)bdos_call(0x48, (mb << 20) + 16);
        if (cpu_extended) cpu_extended_size = mb << 20;
    }
}

// ---- Changing sides ----

enum { REFLECT, REAL_CALL, CALLBACK, HARDWARE, EXCEPTION };

static struct level {
    struct cpu cpu;
    int        kind;
    uint8_t   *registers;                   // for REAL_CALL, see below
} levels[LEVELS];
static int depth = 0;

static uint16_t real_environment, pm_environment;

static struct level *save(int kind)
{
    if (depth == LEVELS) {
        warn(_("Too many nested calls between real and protected mode"));
        finish(255);
    }
    struct level *l = &levels[depth++];
    l->cpu  = cpu;
    l->kind = kind;
    return l;
}

// The PSP contains the environment as a segment, in protected mode as a selector
static void to_real(void)
{
    cpu_mode(0);
    write16(psp, PSP_ENV, real_environment);
}

static void to_protected(void)
{
    cpu_mode(1);
    write16(psp, PSP_ENV, pm_environment);
}

static void restore(const struct cpu *state)
{
    if (state->protected) to_protected();
    else                  to_real();
    cpu = *state;
    if (cpu.protected) reload_segments();
}

static uint32_t reg(int nr)                 // depends on the program
{
    return bits == 32 ? cpu.r[nr].e : cpu.r[nr].x;
}

static void push(uint32_t value)
{
    if (bits == 32) cpu_push32(value);
    else            cpu_push(value);
}

static uint32_t pop(void)
{
    return bits == 32 ? cpu_pop32() : cpu_pop();
}

static void go_to(unsigned selector, uint32_t offset)
{
    cpu_segment(CS, selector);
    if (!cpu.fault) cpu.ip = offset & cpu.ip_mask;
}

static void push_state(void)                // as before an interrupt
{
    push(cpu_flags());
    push(cpu.s[CS]);
    push(cpu.ip);
}

static void pop_state(void)
{
    uint32_t offset = pop();
    unsigned selector = pop();
    cpu_set_flags(pop());
    go_to(selector, offset);
}

static void use_host_stack(void)            // in protected mode
{
    cpu_segment(SS, host_stack);
    cpu.r[SP].e = PM_STACK_TOP - (depth - 1) * LEVEL_STACK;
}

// Start in real mode, on a stack of ours. What runs there returns to
// CALL_REAL_END
static void start_real(void)
{
    to_real();
    cpu.trap = 0;
    for (int i = ES; i <= GS; i++) cpu_segment(i, psp);
    cpu_segment(SS, BIOS_SEGMENT);
    cpu.r[SP].e = REAL_STACK_TOP - (depth - 1) * LEVEL_STACK;
    cpu_segment(CS, BIOS_SEGMENT);
    cpu.ip = STUB(CALL_REAL_END);
}

// ---- Calls from protected to real mode ----

// Registers for real mode in memory: first eight with 32 bits, 0 = not used
static const int8_t order[8] = { DI, SI, BP, -1, BX, DX, CX, AX };
enum { M_FLAGS = 0x20, M_ES = 0x22, M_DS = 0x24, M_FS = 0x26, M_GS = 0x28,
       M_IP = 0x2A, M_CS = 0x2C, M_SP = 0x2E, M_SS = 0x30 };

static unsigned word_at(const uint8_t *p)
{
    return p[0] | p[1] << 8;
}

static void put_word(uint8_t *p, unsigned value)
{
    p[0] = value;
    p[1] = value >> 8;
}

static void load_registers(const uint8_t *p)
{
    for (int i = 0; i < 8; i++)
        if (order[i] >= 0) memcpy(&cpu.r[order[i]].e, &p[4 * i], 4);
    cpu_set_flags(word_at(&p[M_FLAGS]));
    cpu_segment(ES, word_at(&p[M_ES]));
    cpu_segment(DS, word_at(&p[M_DS]));
    cpu_segment(FS, word_at(&p[M_FS]));
    cpu_segment(GS, word_at(&p[M_GS]));
}

static void store_registers(uint8_t *p, const struct cpu *from, unsigned flags)
{
    for (int i = 0; i < 8; i++)
        if (order[i] >= 0) memcpy(&p[4 * i], &from->r[order[i]].e, 4);
    put_word(&p[M_FLAGS], flags);
    put_word(&p[M_ES], from->s[ES]);
    put_word(&p[M_DS], from->s[DS]);
    put_word(&p[M_FS], from->s[FS]);
    put_word(&p[M_GS], from->s[GS]);
}

// An interrupt that the program does not handle itself goes to DOS or the BIOS.
// Pointers in the registers have no meaning there, that is up to the program
static void reflect(int nr)
{
    save(REFLECT);
    start_real();
    cpu_interrupt(nr);
}

// Functions 0300h to 0302h: interrupt, routine with RETF, routine with IRET.
// CX words from the stack go along
static void real_call(int function)
{
    int nr = BL;
    unsigned count = cpu.r[CX].x;
    uint8_t *p = cpu_address(ES, reg(DI));
    uint32_t top = cpu.stack32 ? cpu.r[SP].e : cpu.r[SP].x;
    const uint8_t *words = cpu_address(SS, top);
    if (cpu.fault) return;
    if (count > LEVEL_STACK / 4) count = LEVEL_STACK / 4;

    save(REAL_CALL)->registers = p;
    start_real();
    load_registers(p);
    cpu.trap = 0;
    if (word_at(&p[M_SS]) || word_at(&p[M_SP])) {
        cpu_segment(SS, word_at(&p[M_SS]));
        cpu.r[SP].x = word_at(&p[M_SP]);
    }
    while (count-- > 0) cpu_push(word_at(&words[2 * count]));
    if (function == 0) {
        cpu_interrupt(nr);
        return;
    }
    if (function == 2) cpu_push(cpu_flags());
    cpu_push(BIOS_SEGMENT);
    cpu_push(STUB(CALL_REAL_END));
    cpu_segment(CS, word_at(&p[M_CS]));
    cpu.ip = word_at(&p[M_IP]);
}

void dpmi_real_end(void)
{
    const struct level *l = &levels[--depth];
    const struct cpu real = cpu;
    unsigned flags = cpu_flags();
    restore(&l->cpu);
    if (l->kind == REAL_CALL) {
        store_registers(l->registers, &real, flags);
        cpu.carry = 0;
        return;
    }
    for (int i = AX; i <= DI; i++)
        if (i != SP) cpu.r[i] = real.r[i];
    int interrupt = cpu.interrupt, trap = cpu.trap;
    cpu_set_flags(flags);
    cpu.interrupt = interrupt;
    cpu.trap = trap;
}

// ---- Calls from real to protected mode ----

static struct callback {
    int      used;
    uint16_t selector, registers_selector;
    uint32_t offset, registers_offset;
    unsigned stack;                         // selector for the real stack
} callbacks[CALLBACKS];

void dpmi_callback(int nr)
{
    const struct callback *c = &callbacks[nr];
    if (!c->used) return;
    save(CALLBACK);
    const struct cpu real = cpu;
    unsigned flags = cpu_flags();
    to_protected();
    set_base(find(c->stack), real.base[SS]);
    use_host_stack();
    cpu_segment(DS, c->stack);
    cpu_segment(ES, c->registers_selector);
    cpu_segment(FS, 0);
    cpu_segment(GS, 0);
    cpu.r[SI].e = real.r[SP].x;
    cpu.r[DI].e = c->registers_offset;
    uint8_t *p = cpu_address(ES, reg(DI));
    store_registers(p, &real, flags);
    put_word(&p[M_CS], BIOS_SEGMENT);
    put_word(&p[M_IP], STUB(CALL_CALLBACK + nr));
    put_word(&p[M_SS], real.s[SS]);
    put_word(&p[M_SP], real.r[SP].x);
    cpu.interrupt = cpu.trap = 0;
    push(cpu_flags());
    push(host_code);
    push(PM_SPECIAL + 4 * CALLBACK_END);
    go_to(c->selector, c->offset);
}

// The routine of the program has written to the registers where to go on
static void callback_end(void)
{
    uint8_t *p = cpu_address(ES, reg(DI));
    if (cpu.fault) return;
    depth--;
    to_real();
    load_registers(p);
    cpu_segment(SS, word_at(&p[M_SS]));
    cpu.r[SP].e = word_at(&p[M_SP]);
    cpu_segment(CS, word_at(&p[M_CS]));
    cpu.ip = word_at(&p[M_IP]);
}

static int new_callback(void)
{
    for (int i = 0; i < CALLBACKS; i++) {
        struct callback *c = &callbacks[i];
        if (c->used) continue;
        if (!c->stack) c->stack = new_segment(0, 0xFFFF, DATA, 0);
        if (!c->stack) return 0x8011;
        c->used               = 1;
        c->selector           = cpu.s[DS];
        c->offset             = reg(SI);
        c->registers_selector = cpu.s[ES];
        c->registers_offset   = reg(DI);
        cpu.r[CX].x = BIOS_SEGMENT;
        cpu.r[DX].x = STUB(CALL_CALLBACK + i);
        return 0;
    }
    return 0x8015;
}

static int free_callback(void)
{
    unsigned nr = cpu.r[DX].x / 4 - CALL_CALLBACK;
    if (cpu.r[CX].x != BIOS_SEGMENT || nr >= CALLBACKS) return 0x8024;
    callbacks[nr].used = 0;
    return 0;
}

// ---- Interrupts and exceptions in protected mode ----

static struct { uint16_t selector; uint32_t offset; }
    vectors[256], exceptions[32];           // selector 0 = none

static int is_changed(int nr)
{
    return vectors[nr].selector != host_code
           || vectors[nr].offset != PM_STUBS + 4u * nr;
}

static void int31(void);

static void interrupt(int nr)
{
    if (nr == 0x31)
        int31();
    else if (nr == 0x2F && cpu.r[AX].x == 0x1686)   // is this protected mode?
        cpu.r[AX].x = 0;
    else
        reflect(nr);
}

void cpu_protected_interrupt(int nr)
{
    if (!is_changed(nr)) {
        interrupt(nr);
        return;
    }
    push_state();
    cpu.trap = 0;
    if ((nr >= 0x08 && nr <= 0x0F) || nr == 0x1C) cpu.interrupt = 0;
    go_to(vectors[nr].selector, vectors[nr].offset);
}

// The clock. 0 = the program has no routine for it in protected mode
int dpmi_hardware(int nr)
{
    if (!bits || !is_changed(nr)) return 0;
    if (!cpu.protected) {
        save(HARDWARE);
        to_protected();
        use_host_stack();
        for (int i = ES; i <= GS; i++)
            if (i != CS && i != SS) cpu_segment(i, 0);
        cpu_segment(CS, host_code);
        cpu.ip = PM_SPECIAL + 4 * HARDWARE_END;
    }
    cpu.halted = 0;
    cpu_protected_interrupt(nr);
    return 1;
}

void cpu_exception(int nr, unsigned error)
{
    if (exceptions[nr].selector) {
        const struct cpu old = cpu;
        save(EXCEPTION);
        use_host_stack();
        push(old.s[SS]);
        push(old.r[SP].e);
        push(cpu_flags());
        push(old.s[CS]);
        push(old.ip);
        push(error);
        push(host_code);
        push(PM_SPECIAL + 4 * EXCEPTION_END);
        cpu.interrupt = cpu.trap = 0;
        go_to(exceptions[nr].selector, exceptions[nr].offset);
    } else if (nr < 6 && is_changed(nr)) {
        cpu_protected_interrupt(nr);
    } else {
        fatal(nr == 0 ? _("Division by zero at")
              : nr == 6 ? _("Unknown instruction at")
                        : _("Access to memory that does not exist, at"),
              cpu.s[CS], cpu.ip);
    }
    if (cpu.fault)                          // the routine does not exist, either
        fatal(_("Access to memory that does not exist, at"), cpu.s[CS],
              cpu.ip);
}

static void exception_end(void)
{
    depth--;
    pop();                                  // error code
    uint32_t offset = pop();
    unsigned selector = pop();
    cpu_set_flags(pop());
    uint32_t stack = pop();
    cpu_segment(SS, pop());
    cpu.r[SP].e = stack;
    go_to(selector, offset);
}

// ---- Switching for good ----

// Answer to int 2Fh, function 1687h
void dpmi_info(void)
{
    cpu.r[AX].x = 0;
    cpu.r[BX].x = 1;                        // also for programs with 32 bits
    CL = 3;                                 // 80386
    cpu.r[DX].x = 0x005A;                   // version 0.90
    cpu.r[SI].x = 0;                        // needs no memory of the program
    cpu_segment(ES, BIOS_SEGMENT);
    cpu.r[DI].x = STUB(CALL_DPMI);
}

static void make_routines(void)
{
    for (int i = 0; i < 256; i++) {
        uint8_t *code = address(BIOS_SEGMENT, PM_STUBS + 4 * i);
        code[0] = 0xF1;
        code[1] = i;
        code[2] = 0xCF;
        vectors[i].selector = host_code;
        vectors[i].offset   = PM_STUBS + 4 * i;
    }
    for (int i = 0; i < SPECIALS; i++) {
        uint8_t *code = address(BIOS_SEGMENT, PM_SPECIAL + 4 * i);
        code[0] = 0xF1;
        code[1] = i;
    }
    write8(BIOS_SEGMENT, PM_FAR_RETURN, 0xCB);
}

// The program calls this in real mode, with 1 in AX if it has 32 bits. It returns
// in protected mode, with selectors for the same segments
void dpmi_start(void)
{
    unsigned offset = cpu_pop(), segment = cpu_pop();
    int big = cpu.r[AX].x & 1 ? BIG : 0;
    if (bits) {                             // only once
        cpu.carry = 1;
        cpu_segment(CS, segment);
        cpu.ip = offset;
        return;
    }
    bits = big ? 32 : 16;
    get_extended_memory();
    host_code  = new_segment(BIOS_SEGMENT << 4, 0xFFFF, CODE, big);
    host_stack = new_segment(BIOS_SEGMENT << 4, 0xFFFF, DATA, BIG);
    make_routines();

    unsigned code  = new_segment(segment << 4, 0xFFFF, CODE, 0);
    unsigned data  = selector_of_segment(cpu.s[DS]);
    unsigned stack = selector_of_segment(cpu.s[SS]);
    unsigned prefix = new_segment(psp << 4, 0xFF, DATA, 0);
    real_environment = read16(psp, PSP_ENV);
    pm_environment = real_environment ? selector_of_segment(real_environment)
                                      : 0;
    to_protected();
    cpu.r[SP].e = cpu.r[SP].x;
    cpu_segment(SS, stack);
    cpu_segment(DS, data);
    cpu_segment(ES, prefix);
    cpu_segment(FS, 0);
    cpu_segment(GS, 0);
    go_to(code, offset);
    cpu.carry = 0;
    cpu.interrupt = 1;
}

// Function 0306h: the program changes sides on its own and passes the new
// segments and pointers in registers
void dpmi_switch(int protected)
{
    const struct cpu old = cpu;
    if (protected) to_protected();
    else           to_real();
    cpu_segment(DS, old.r[AX].x);
    cpu_segment(ES, old.r[CX].x);
    cpu_segment(SS, old.r[DX].x);
    if (protected) {
        cpu_segment(FS, 0);
        cpu_segment(GS, 0);
        cpu.r[SP].e = bits == 32 ? old.r[BX].e : old.r[BX].x;
        go_to(old.r[SI].x, bits == 32 ? old.r[DI].e : old.r[DI].x);
    } else {
        cpu.r[SP].e = old.r[BX].x;
        cpu_segment(CS, old.r[SI].x);
        cpu.ip = old.r[DI].x;
    }
}

// Instruction F1h in protected mode
int dpmi_call(int nr)
{
    if (cpu.ip < PM_SPECIAL) {
        // An interrupt again, but the program has called the old routine itself.
        // Go back first, so that the results do not get lost with IRET
        // The end of the program does not go back, so it may lack an address
        if (nr != 0x21 || AH != 0x4C) pop_state();
        if (!cpu.fault) interrupt(nr);
        return 0;
    }
    switch (nr) {
        case CALLBACK_END:  callback_end();         break;
        case HARDWARE_END:  restore(&levels[--depth].cpu);  break;
        case EXCEPTION_END: exception_end();        break;
        case TO_REAL:       dpmi_switch(0);         break;
    }
    return 0;
}

// ---- Functions of int 31h ----

#define NO_FUNCTION     0x8001
#define NO_SELECTOR     0x8022
#define NO_DESCRIPTORS  0x8011
#define NO_MEMORY       0x8013
#define NO_HANDLE       0x8023

static uint32_t pair(int up, int low)           // BX:CX and so on
{
    return cpu.r[up].x << 16 | cpu.r[low].x;
}

static void set_pair(int up, int low, uint32_t value)
{
    cpu.r[up].x  = value >> 16;
    cpu.r[low].x = value;
}

static int descriptor_function(int nr)          // 00xxh
{
    unsigned selector = cpu.r[BX].x;
    uint8_t *d = find(selector);
    if (nr == 0x00) {
        selector = new_selectors(cpu.r[CX].x);
        if (!selector) return NO_DESCRIPTORS;
        cpu.r[AX].x = selector;
        return 0;
    }
    if (nr == 0x02) {
        selector = selector_of_segment(selector);
        if (!selector) return NO_DESCRIPTORS;
        cpu.r[AX].x = selector;
        return 0;
    }
    if (nr == 0x03) {                           // distance between two
        cpu.r[AX].x = 8;
        return 0;
    }
    if (nr == 0x0D) {                           // a certain one
        unsigned i = selector >> 3;
        if (!(selector & 4) || i >= SELECTORS || used[i]) return NO_DESCRIPTORS;
        used[i] = 1;
        memset(table[i], 0, 8);
        table[i][5] = DATA;
        return 0;
    }
    if (!d) return NO_SELECTOR;
    switch (nr) {
        case 0x01:
            free_selector(selector);
            return 0;
        case 0x06:
            set_pair(CX, DX, get_base(d));
            return 0;
        case 0x07: set_base(d, pair(CX, DX));   break;
        case 0x08: set_limit(d, pair(CX, DX));  break;
        case 0x09:
            d[5] = CL;
            if (bits == 32) d[6] = (d[6] & 0x0F) | (CH & 0xF0);
            break;
        case 0x0A: {                            // the same as data
            unsigned copy = new_selectors(1);
            if (!copy) return NO_DESCRIPTORS;
            memcpy(find(copy), d, 8);
            find(copy)[5] = DATA;
            cpu.r[AX].x = copy;
            return 0;
        }
        case 0x0B: memcpy(cpu_address(ES, reg(DI)), d, 8);  return 0;
        case 0x0C: memcpy(d, cpu_address(ES, reg(DI)), 8);  break;
        default:   return NO_FUNCTION;
    }
    reload_segments();
    return 0;
}

// Memory of DOS. Up to 64 KB belong to a selector with 16 bits
static int dos_memory(int nr)                   // 01xxh
{
    unsigned largest, size = cpu.r[BX].x, segment;
    int error;
    if (nr == 0x00) {
        unsigned count = size ? (size + 0xFFF) / 0x1000 : 1;
        segment = memory_get(size, psp, &largest);
        if (!segment) {
            cpu.r[BX].x = largest;
            return DOS_MEMORY;
        }
        unsigned selector = new_selectors(count);
        if (!selector) {
            memory_release(segment);
            return NO_DESCRIPTORS;
        }
        for (unsigned i = 0; i < count; i++) {
            uint8_t *d = find(selector + 8 * i);
            uint32_t rest = (size << 4) - (i << 16);
            set_base(d, (segment << 4) + (i << 16));
            if (rest > 0x10000 && (i > 0 || bits == 16)) rest = 0x10000;
            set_limit(d, rest ? rest - 1 : 0);
        }
        cpu.r[AX].x = segment;
        cpu.r[DX].x = selector;
        return 0;
    }
    uint8_t *d = find(cpu.r[DX].x);
    if (!d) return NO_SELECTOR;
    segment = get_base(d) >> 4;
    if (nr == 0x01) {
        error = memory_release(segment);
        for (unsigned s = cpu.r[DX].x, i = 0; !error; s += 8, i++) {
            uint8_t *next = find(s);
            if (!next || get_base(next) != (segment << 4) + (i << 16)) break;
            free_selector(s);
        }
        return error;
    }
    if (nr != 0x02) return NO_FUNCTION;
    error = memory_resize(segment, size, &largest);
    if (error == DOS_MEMORY) cpu.r[BX].x = largest;
    if (!error) set_limit(d, size ? (size << 4) - 1 : 0);
    reload_segments();
    return error;
}

static int vector_function(int nr)              // 02xxh
{
    uint32_t offset = reg(DX);
    switch (nr) {
        case 0x00:                              // of real mode
            cpu.r[CX].x = vector_segment(BL);
            cpu.r[DX].x = read16(0, BL * 4);
            return 0;
        case 0x01:
            write16(0, BL * 4, cpu.r[DX].x);
            write16(0, BL * 4 + 2, cpu.r[CX].x);
            return 0;
        case 0x02:                              // exceptions
        case 0x03:
            if (BL >= 32) return 0x8021;
            if (nr == 0x03) {
                // Our own address means: no routine any more
                exceptions[BL].selector = cpu.r[CX].x == host_code
                                          ? 0 : cpu.r[CX].x;
                exceptions[BL].offset   = offset;
                return 0;
            }
            cpu.r[CX].x = exceptions[BL].selector;
            offset      = exceptions[BL].offset;
            if (!cpu.r[CX].x) {
                cpu.r[CX].x = host_code;
                offset      = PM_FAR_RETURN;
            }
            break;
        case 0x04:                              // interrupts
            cpu.r[CX].x = vectors[BL].selector;
            offset      = vectors[BL].offset;
            break;
        case 0x05:
            if (!cpu_descriptor(cpu.r[CX].x)) return NO_SELECTOR;
            vectors[BL].selector = cpu.r[CX].x;
            vectors[BL].offset   = offset;
            return 0;
        default:
            return NO_FUNCTION;
    }
    if (bits == 32) cpu.r[DX].e = offset;
    else            cpu.r[DX].x = offset;
    return 0;
}

static int memory_function(int nr)              // 05xxh
{
    int i;
    uint32_t start;
    switch (nr) {
        case 0x00: {                            // how much is there?
            uint32_t info[12];
            memset(info, 0xFF, sizeof info);
            info[0] = largest_gap();
            info[1] = info[2] = info[3] = info[0] / PAGE;
            info[4] = info[6] = cpu_extended_size / PAGE;
            info[5] = info[7] = all_gaps() / PAGE;
            info[8] = 0;
            memcpy(cpu_address(ES, reg(DI)), info, sizeof info);
            return 0;
        }
        case 0x01:
            start = get_block(pair(BX, CX));
            break;
        case 0x02:
        case 0x03:
            i = find_block(pair(SI, DI));
            if (i < 0) return NO_HANDLE;
            if (nr == 0x02) {
                free_block(i);
                return 0;
            }
            start = resize_block(i, pair(BX, CX));
            break;
        default:
            return NO_FUNCTION;
    }
    if (!start) return NO_MEMORY;
    set_pair(BX, CX, start);
    set_pair(SI, DI, start);                    // the handle is the address
    return 0;
}

static int other_function(unsigned nr)
{
    int old = cpu.interrupt;
    switch (nr) {
        case 0x0303: return new_callback();
        case 0x0304: return free_callback();
        case 0x0305:                            // nothing to save for a switch
            cpu.r[AX].x = 0;
            cpu.r[BX].x = BIOS_SEGMENT;
            cpu.r[CX].x = FAR_RETURN;
            cpu.r[SI].x = host_code;
            cpu.r[DI].e = PM_FAR_RETURN;
            return 0;
        case 0x0306:
            cpu.r[BX].x = BIOS_SEGMENT;
            cpu.r[CX].x = STUB(CALL_TO_PROTECTED);
            cpu.r[SI].x = host_code;
            cpu.r[DI].e = PM_SPECIAL + 4 * TO_REAL;
            return 0;
        case 0x0400:                            // version
            cpu.r[AX].x = 0x005A;
            cpu.r[BX].x = 0x0003;               // 80386, interrupts in real mode
            CL = 3;
            cpu.r[DX].x = 0x0870;               // where IRQ 0 and 8 are
            return 0;
        case 0x0600: case 0x0601: case 0x0602: case 0x0603:
        case 0x0702: case 0x0703:               // there is no swapping
        case 0x0801:
            return 0;
        case 0x0604:
            set_pair(BX, CX, PAGE);
            return 0;
        case 0x0800:                            // address of hardware
            return pair(BX, CX) < MEMORY_SIZE ? 0 : 0x8003;
        case 0x0900: case 0x0901: case 0x0902:  // interrupts off, on, ask
            if (nr != 0x0902) cpu.interrupt = nr & 1;
            AL = old;
            return 0;
        case 0x0E00:                            // no coprocessor
            cpu.r[AX].x = 0;
            return 0;
        case 0x0E01:
            return 0;
    }
    return NO_FUNCTION;
}

static void int31(void)
{
    unsigned nr = cpu.r[AX].x;
    int error;
    if (nr >= 0x0300 && nr <= 0x0302) {
        real_call(nr & 3);                      // the result comes later
        return;
    }
    switch (nr >> 8) {
        case 0x00: error = descriptor_function(nr);         break;
        case 0x01: error = dos_memory(nr & 0xFF);           break;
        case 0x02: error = vector_function(nr & 0xFF);      break;
        case 0x05: error = memory_function(nr & 0xFF);      break;
        default:   error = other_function(nr);
    }
    cpu.carry = error != 0;
    if (error) cpu.r[AX].x = error;
}
