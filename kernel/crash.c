// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// crash.c: a program has made an error that the processor noticed. Tell which one and where,
// with the names that TCC writes behind the program, see program.h

#include "bdos.h"
#include "bios.h"
#include "core.h"
#include "fork.h"
#include "log.h"
#include "mmu.h"
#include "path.h"
#include "program.h"

#define FIRST 6                 // show so many calls from the top
#define LAST  3                 // and so many from the bottom, main() is there
#define NAME  64

struct place {
    uint64_t address;           // in memory
    uint32_t look_up;           // the same in the file
    int      known;             // within the program
    uint32_t function, file, line, has_function;
};

// ---- Output ----

static char     text[200];
static unsigned length;

static void add(const char *s)
{
    while (*s && length < sizeof text - 1) text[length++] = *s++;
    text[length] = 0;
}

static void add_number(uint64_t n, unsigned base)
{
    char digits[24];
    int i = sizeof digits - 1;
    digits[i] = 0;
    do digits[--i] = "0123456789ABCDEF"[n % base];
    while (n /= base);
    if (base == 16) add("0x");
    add(&digits[i]);
}

// On the second core the screen belongs to another program
static void end_line(void)
{
    if (core_number() != 0) {
        log_text(LOG_WARN, "core", text);
    } else {
        print(text);
        print("\r\n");
    }
    length = 0;
    text[0] = 0;
}

// ---- Names ----

struct source {
    struct location     l;
    struct fat_entry    f;
    struct fat_cursor   c;
    uint32_t            start;          // of the names in the file
    struct debug_header h;
};

static int get(struct source *s, uint32_t position, void *to, uint32_t size)
{
    return fat_read_at(s->l.volume, &s->c, position, to, size) == size;
}

static int open_source(struct source *s, const char *name)
{
    struct program_header p;
    if (program_find(name, &s->l, &s->f) != 0) return 0;
    fat_open(&s->c, &s->f);
    if (!get(s, 0, &p, sizeof p)) return 0;
    s->start = p.file_size;
    if (!get(s, s->start, &s->h, sizeof s->h)) return 0;
    for (int i = 0; i < 8; i++)
        if (s->h.magic[i] != DEBUG_MAGIC[i]) return 0;
    uint64_t size = sizeof s->h + (uint64_t)s->h.functions * sizeof(struct debug_function)
                    + (uint64_t)s->h.lines * sizeof(struct debug_line) + s->h.strings;
    return size <= s->f.size - s->start;
}

// The lists are sorted, so the last entry before an address is the right one
static void look_up(struct source *s, struct place *places, int count)
{
    static union {
        struct debug_function functions[128];
        struct debug_line     lines[128];
    } buf;
    uint32_t at = s->start + sizeof s->h, n;

    for (uint32_t i = 0; i < s->h.functions; i += n) {
        n = s->h.functions - i < 128 ? s->h.functions - i : 128;
        if (!get(s, at, buf.functions, n * sizeof *buf.functions)) return;
        at += n * sizeof *buf.functions;
        for (uint32_t k = 0; k < n; k++)
            for (int p = 0; p < count; p++)
                if (places[p].known && buf.functions[k].address <= places[p].look_up) {
                    places[p].function = buf.functions[k].name;
                    places[p].has_function = 1;
                }
    }
    for (uint32_t i = 0; i < s->h.lines; i += n) {
        n = s->h.lines - i < 128 ? s->h.lines - i : 128;
        if (!get(s, at, buf.lines, n * sizeof *buf.lines)) return;
        at += n * sizeof *buf.lines;
        for (uint32_t k = 0; k < n; k++)
            for (int p = 0; p < count; p++)
                if (places[p].known && buf.lines[k].address <= places[p].look_up) {
                    places[p].file = buf.lines[k].file;
                    places[p].line = buf.lines[k].line;
                }
    }
}

static void get_name(struct source *s, uint32_t name, char *to)
{
    uint32_t at = s->f.size;
    uint64_t strings = (uint64_t)s->start + sizeof s->h
                       + (uint64_t)s->h.functions * sizeof(struct debug_function)
                       + (uint64_t)s->h.lines * sizeof(struct debug_line);
    to[0] = 0;
    if (name >= s->h.strings) return;
    at = strings + name;
    int64_t n = fat_read_at(s->l.volume, &s->c, at, to, NAME - 1);
    to[n > 0 ? n : 0] = 0;
    for (char *c = to; *c; c++)
        if ((uint8_t)*c < ' ') *c = '?';
}

static int same(const char *a, const char *b)
{
    while (*a && *a == *b) a++, b++;
    return *a == *b;
}

// ---- Who called whom ----

static struct place make_place(uint64_t address, int call)
{
    const struct slot *slot = exec_slot();
    struct place p = { .address = address };
    p.known = address >= slot->base && address < slot->base + slot->size;
    // A call returns to the instruction after it, but the line is that of the call
    p.look_up = address - slot->base + PROGRAM_LINKED - (call ? 4 : 0);
    return p;
}

// In which function is this address? The start of its name in the file, 0 = not known
static uint32_t function_of(struct source *s, uint64_t address, int call)
{
    struct place p = make_place(address, call);
    look_up(s, &p, 1);
    return p.has_function ? p.function + 1 : 0;
}

static struct place places[FIRST + LAST];
static unsigned     total;              // also those that we do not keep

static void add_place(uint64_t address, int call)
{
    if (total >= FIRST + LAST)
        for (int i = FIRST; i < FIRST + LAST - 1; i++) places[i] = places[i + 1];
    places[total < FIRST + LAST ? total : FIRST + LAST - 1] = make_place(address, call);
    total++;
}

// Every function stores x29 and its return address, and x29 then points there
static void find_calls(struct source *s, const struct frame *f)
{
    const struct slot *slot = exec_slot();
    uint64_t end = slot->base + slot->size, at = f->x[29], last = 0;
    uint64_t back = f->x[30];

    total = 0;
    add_place(f->elr, 0);
    int fits = at % 8 == 0 && at >= slot->base && at <= end - 16;
    uint64_t stored = fits ? ((uint64_t *)at)[1] : 0;
    // A small function does not store x30, then its caller is only there. Otherwise x30 is
    // the same as the stored one, or left over from a call within this function
    if (back != stored && back >= slot->base && back < end
        && (!s || function_of(s, back, 1) != function_of(s, f->elr, 0)))
        add_place(back, 1);
    while (fits && at > last) {
        uint64_t *entry = (uint64_t *)at;
        if (entry[1] < slot->base || entry[1] >= end) break;    // the start of the program
        add_place(entry[1], 1);
        last = at;
        at = entry[0];
        fits = at % 8 == 0 && at >= slot->base && at <= end - 16;
    }
}

static void show_calls(struct source *s)
{
    char name[NAME];
    unsigned count = total < FIRST + LAST ? total : FIRST + LAST;

    if (s) look_up(s, places, count);
    for (unsigned i = 0; i < count; i++) {
        struct place *p = &places[i];
        if (i == FIRST && total > FIRST + LAST) {
            add("    ... ");
            add_number(total - FIRST - LAST, 10);
            add(" more calls ...");
            end_line();
        }
        if (i == 0 && !p->known && total > 1) continue;     // the description says it already
        name[0] = 0;
        if (s && p->has_function) get_name(s, p->function, name);
        if (i > 0 && same(name, "dos_main")) break;         // belongs to the C library
        add(i == 0 ? "    in " : "    called from ");
        if (name[0]) {
            add(name);
            add("()");
        } else {
            add_number(p->known ? p->address - exec_slot()->base + PROGRAM_LINKED
                                : p->address, 16);
        }
        if (s && p->line) {
            get_name(s, p->file, name);
            add(", ");
            add(name);
            add(" line ");
            add_number(p->line, 10);
        }
        end_line();
    }
}

// ---- The error ----

static void describe(uint64_t nr, const struct frame *f, uint64_t esr, uint64_t far)
{
    const uint64_t cause = esr >> 26 & 0x3F, detail = esr & 0x3F;
    const char *access = esr & 1 << 6 ? "writing to" : "reading from";

    if (nr == 11) {
        add("a device reported an error, maybe from an address that does not exist");
    } else if (nr != 8) {
        add("unexpected exception ");
        add_number(nr, 10);
    } else if (cause == 0x24 && mmu_protected(exec_level(), far)) {
        add("the stack is full. Endless recursion, or too large variables?");
    } else if (cause == 0x24 && detail == 0x21) {
        add(access);
        add(" an address that is not aligned, ");
        add_number(far, 16);
    } else if (cause == 0x24) {
        add(access);
        add(" address ");
        add_number(far, 16);
        add(far < 0x10000 ? ", a null pointer" : ", there is no memory for programs");
    } else if (cause == 0x20 || cause == 0x22) {
        add("jump to address ");
        add_number(f->elr, 16);
        add(f->elr == 0 ? ", a null pointer" : ", there is no program");
    } else if (cause == 0) {
        add("instruction that does not exist");
    } else if (cause == 0x3C) {
        add("breakpoint");
    } else {
        add("exception with the cause ");
        add_number(cause, 16);
    }
}

void crash(uint64_t nr, struct frame *f, uint64_t esr, uint64_t far)
{
    static struct source source;
    const int aborted = nr == 8 && (esr >> 26 & 0x3F) == 0x3C && (esr & 0xFFFF) == BRK_ABORT;

    // The path of the program follows the environment
    const char *path = exec_environment(), *end = path + ENV_SIZE - 4;
    while (path < end && (path[0] || path[1])) path++;
    path += 4;
    int n = 0;
    while (path + n < end && path[n]) n++;
    if (path >= end || n == 0 || n >= PATH_SIZE || path + n >= end) path = 0;
    struct source *s = path && open_source(&source, path) ? &source : 0;

    length = 0;
    if (aborted) {                      // abort() has already printed something
        if (s) {
            find_calls(s, f);
            show_calls(s);
        }
        program_end(EXIT_ABORT);
    }
    if (core_number() == 0) {
        bios.graphics(0);               // otherwise nobody can read it
        print_now();
        print("\x1b[0m\x1b[?25h\r\n");
    }
    const char *name = path ? path : "program";
    for (const char *c = name; *c; c++)
        if (*c == '\\') name = c + 1;
    if (core_number() == 0) add("*** ");
    add(name);
    add(" crashed: ");
    describe(nr, f, esr, far);
    end_line();
    find_calls(s, f);
    show_calls(s);
    program_end((uint64_t)-1);
}
