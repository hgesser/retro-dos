// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// exec.c: load and start programs

#include "bdos.h"
#include "bios.h"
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

// built in, in case A:\dos\command.com is missing or does not fit the kernel
static const uint8_t command_com[] = {
#embed "tools/command/command.com"
};

static unsigned level = 0;      // number of loaded programs
static uint64_t last_code = 0;
static int handles_break[PROG_MAX + 1];

// May a program with this header start? 0 = yes, otherwise ERR_...
static int check_header(const struct program_header *h, uint64_t size)
{
    if (size == 0) return ERR_FORMAT;
    if (size < sizeof *h) return ERR_FOREIGN;
    for (int i = 0; i < 8; i++)
        if (h->magic[i] != PROGRAM_MAGIC[i]) return ERR_FOREIGN;
    if (h->version > PROGRAM_VERSION) return ERR_VERSION;
    if (size < h->file_size) return ERR_FORMAT;     // truncated
    if (size > PROG_ROOM || h->memory_size > PROG_ROOM) return ERR_MEMORY;
    return 0;
}

// Load a program to base, returns the size or ERR_...
static int64_t load_file(const char *name, uint64_t base)
{
    struct location l;
    struct fat_entry f;
    struct fat_cursor c;
    struct program_header h;

    int error = path_find(name, &l, &f);
    if (error) return error;
    if (f.attr & ATTR_DIR) return ERR_NOT_FOUND;

    // Read only the header first, the file could be anything
    fat_open(&c, &f);
    int64_t n = fat_read_at(l.volume, &c, 0, &h, sizeof h);
    if (n < 0) return ERR_NOT_FOUND;
    error = check_header(&h, n < (int64_t)sizeof h ? (uint64_t)n : f.size);
    if (error) return error;
    return fat_read(l.volume, &f, (void *)base) == 0 ? (int64_t)f.size
                                                    : ERR_NOT_FOUND;
}

static int64_t load_program(const char *name, uint64_t base)
{
    int64_t size = load_file(name, base);
    if (size < 0 && same_name(name, "a:\\dos\\command.com")) {
        // missing or unusable, so take the built-in one
        uint8_t *dst = (uint8_t *)base;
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
    if (level >= PROG_MAX)
        return ERR_MEMORY;

    uint64_t base = PROG_BASE + level * PROG_SIZE;
    int64_t size = load_program(name, base);
    if (size < 0)
        return (int)size;
    mmu_code_loaded(base, size);

    char *own_env = (char *)base + PROG_SIZE - ENV_SIZE;
    if (!env && level > 0)
        env = own_env - PROG_SIZE;          // that of the caller
    copy_env(own_env, env, name);

    level++;
    handles_break[level] = 0;
    file_inherit(level);
    int graphics = bios.graphics(0);        // the new one starts with text
    last_code = run_user(base, (uint64_t)own_env, args, own_env);
    bios.graphics(0);
    bios.graphics(graphics);
    bios.set_glyphs(0, 256, 0);             // images of characters as usual
    file_close_all(level);
    net_close_all(level);
    memory_free_all(level);
    level--;
    return 0;
}

unsigned exec_level(void)
{
    return level;
}

int *exec_handles_break(void)
{
    return &handles_break[level];
}

uint64_t exec_code(void)
{
    return last_code;
}
