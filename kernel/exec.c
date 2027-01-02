// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// exec.c: load and start programs

#include "bdos.h"
#include "bios.h"
#include "core.h"
#include "path.h"
#include "program.h"
#include "file.h"
#include "memory.h"
#include "mmu.h"
#include "net.h"

#define PROG_BASE 0x200000UL    // slot 0, must match program.ld
#define PROG_SIZE 0x200000UL    // 2 MB per program, with the environment
                                // at the end and the stack below it
#define PROG_STACK 0x10000UL    // at least this much is left for the stack
#define PROG_ROOM  (PROG_SIZE - PROG_STACK - ENV_SIZE)

// Larger programs get an area behind the RAM disk instead, see memory.c. It has this
// much room for the stack, the environment and the first malloc()
#define LARGE_EXTRA 0x400000UL
#define LINKS_MAX   4       // a link may lead to another one, so many times
#define LARGE_MAX   0x10000000UL    // 256 MB, more than that is a broken header

// built in, in case A:\dos\command.com is missing or does not fit the kernel
static const uint8_t command_com[] = {
#embed "tools/command/command.com"
};

// Number of loaded programs of each core, counted from FIRST_LEVEL of the core
static unsigned levels[CORES] = { FIRST_LEVEL(0), FIRST_LEVEL(1) };
static uint64_t last_code[CORES];
static int handles_break[LEVELS];
static char *environments[LEVELS];          // of the loaded programs

// May a program with this header start? 0 = yes, otherwise ERR_...
static int check_header(const struct program_header *h, uint64_t size)
{
    if (size == 0) return ERR_FORMAT;
    if (size < sizeof *h) return ERR_FOREIGN;
    for (int i = 0; i < 8; i++)
        if (h->magic[i] != PROGRAM_MAGIC[i]) return ERR_FOREIGN;
    if (h->version > PROGRAM_VERSION) return ERR_VERSION;
    if (size < h->file_size) return ERR_FORMAT;     // truncated
    if (size > LARGE_MAX || h->memory_size > LARGE_MAX) return ERR_MEMORY;
    return 0;
}

static struct slot slots[LEVELS];           // where they are

// If the program does not fit into the usual slot, find another one for it. The usual
// ones are for core 0
static int find_slot(struct slot *slot, uint64_t need)
{
    if (need <= PROG_ROOM && core_number() == 0) return 0;
    slot->size = need + LARGE_EXTRA;
    slot->base = memory_allocate(slot->size);
    return slot->base ? 0 : ERR_MEMORY;
}

// Is this the text of a link, see program.h? Then write the name of its target to "to".
// 1 = yes, 0 = no, otherwise ERR_...
static int read_link(const char *name, const char *text, int64_t size, char *to)
{
    static const char magic[] = LINK_MAGIC;
    int64_t at = 0;
    for (; magic[at]; at++)
        if (at >= size || text[at] != magic[at]) return 0;
    while (at < size && (text[at] == ' ' || text[at] == '\t')) at++;
    int64_t end = at;
    while (end < size && (uint8_t)text[end] >= ' ') end++;
    while (end > at && text[end - 1] == ' ') end--;
    if (end == at) return ERR_FORMAT;

    // Without a drive or a slash at the start it is seen from the directory of the link
    int n = 0;
    if (text[at] != '\\' && text[at] != '/' && !(at + 1 < end && text[at + 1] == ':'))
        for (int i = 0; name[i]; i++)
            if (name[i] == '\\' || name[i] == '/' || name[i] == ':') n = i + 1;
    if (n + end - at >= PATH_SIZE) return ERR_FORMAT;
    for (int i = 0; i < n; i++) to[i] = name[i];
    while (at < end) to[n++] = text[at++];
    to[n] = 0;
    return 1;
}

// Find the file of a program, also through links. 0 or ERR_...
int program_find(const char *name, struct location *l, struct fat_entry *f)
{
    char text[PATH_SIZE + sizeof LINK_MAGIC];
    char names[2][PATH_SIZE];
    struct fat_cursor c;

    for (int links = 0; ; links++) {
        int error = path_find(name, l, f);
        if (error) return error;
        if (f->attr & ATTR_DIR) return ERR_NOT_FOUND;
        fat_open(&c, f);
        int64_t n = fat_read_at(l->volume, &c, 0, text, sizeof text);
        if (n < 0) return ERR_NOT_FOUND;
        error = read_link(name, text, n, names[links % 2]);
        if (error <= 0) return error;
        if (links == LINKS_MAX) return ERR_FORMAT;      // probably in a circle
        name = names[links % 2];
    }
}

// Load a program, returns the size or ERR_...
static int64_t load_file(const char *name, struct slot *slot)
{
    struct location l;
    struct fat_entry f;
    struct fat_cursor c;
    struct program_header h;

    int error = program_find(name, &l, &f);
    if (error) return error;

    // Read only the header first, the file could be anything
    fat_open(&c, &f);
    int64_t n = fat_read_at(l.volume, &c, 0, &h, sizeof h);
    if (n < 0) return ERR_NOT_FOUND;
    error = check_header(&h, n < (int64_t)sizeof h ? (uint64_t)n : f.size);
    if (error) return error;
    error = find_slot(slot, h.file_size > h.memory_size ? h.file_size : h.memory_size);
    if (error) return error;
    // What follows after the program is for crash.c
    if (h.file_size >= sizeof h) f.size = h.file_size;
    return fat_read(l.volume, &f, (void *)slot->base) == 0 ? (int64_t)f.size
                                                    : ERR_NOT_FOUND;
}

static int64_t load_program(const char *name, struct slot *slot)
{
    const struct slot usual = *slot;
    int64_t size = load_file(name, slot);
    if (size < 0 && same_name(name, "a:\\dos\\command.com")) {
        // missing or unusable, so take the built-in one
        *slot = usual;
        uint8_t *dst = (uint8_t *)slot->base;
        for (uint64_t i = 0; i < sizeof command_com; i++)
            dst[i] = command_com[i];
        return sizeof command_com;
    }
    return size;
}

// Copy the environment, it ends with two zeros. The path of the program follows
static void copy_env(char *dst, const char *src, const char *name)
{
    const unsigned max = ENV_SIZE - PATH_SIZE - 4;
    unsigned n = 0;
    while (src && (src[n] || (n > 0 && src[n - 1])) && n < max) {
        dst[n] = src[n];
        n++;
    }
    if (n == max) dst[n++] = 0;         // truncated
    dst[n++] = 0;
    dst[n++] = 1;
    dst[n++] = 0;
    if (path_full(name, &dst[n]) != 0) dst[n] = 0;
}

int exec(const char *name, const char *args, const char *env)
{
    const unsigned core = core_number(), first = FIRST_LEVEL(core);
    unsigned level = levels[core];
    if (level - first >= PROG_MAX)
        return ERR_MEMORY;

    // From here on memory belongs to the new program
    struct slot slot = { PROG_BASE + level * PROG_SIZE, PROG_SIZE };
    levels[core] = ++level;
    int64_t size = load_program(name, &slot);
    if (size < 0) {
        memory_free_all(level);
        levels[core]--;
        return (int)size;
    }
    mmu_code_loaded(slot.base, size);

    char *own_env = (char *)(slot.base + slot.size - ENV_SIZE);
    if (!env)
        env = environments[level - 1];      // that of the caller
    copy_env(own_env, env, name);
    environments[level] = own_env;
    slots[level] = slot;

    handles_break[level] = 0;
    file_inherit(level);
    int graphics = core == 0 ? bios.graphics(0) : 0;    // the new one starts with text
    kernel_unlock();
    last_code[core] = run_user(slot.base, (uint64_t)own_env, args, own_env);
    // exit_user() comes from the kernel, so we have the lock again
    if (core == 0) {
        bios.graphics(0);
        bios.graphics(graphics);
        bios.set_glyphs(0, 256, 0);         // images of characters as usual
    }
    mmu_unprotect(level);
    file_close_all(level);
    net_close_all(level);
    memory_free_all(level);
    levels[core]--;
    return 0;
}

unsigned exec_level(void)
{
    return levels[core_number()];
}

const char *exec_environment(void)
{
    return environments[exec_level()];
}

const struct slot *exec_slot(void)
{
    return &slots[exec_level()];
}

int *exec_handles_break(void)
{
    return &handles_break[exec_level()];
}

uint64_t exec_code(void)
{
    return last_code[core_number()];
}
