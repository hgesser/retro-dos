// Retro-DOS
// exec.c: Programme laden und starten

#include "bdos.h"
#include "bios.h"
#include "path.h"
#include "program.h"
#include "file.h"
#include "memory.h"
#include "mmu.h"

#define PROG_BASE 0x200000UL    // Platz 0, muss zu program.ld passen
#define PROG_SIZE 0x200000UL    // 2 MB je Programm, am Ende die Umgebung
                                // und darunter der Stack
#define PROG_STACK 0x10000UL    // so viel bleibt mindestens für den Stack
#define PROG_ROOM  (PROG_SIZE - PROG_STACK - ENV_SIZE)

// eingebaut, falls A:\dos\command.com fehlt oder nicht zum Kernel passt
static const uint8_t command_com[] = {
#embed "tools/command/command.com"
};

static unsigned level = 0;      // Zahl der geladenen Programme
static uint64_t last_code = 0;
static int handles_break[PROG_MAX + 1];

// Darf ein Programm mit diesem Kopf starten? 0 = ja, sonst ERR_...
static int check_header(const struct program_header *h, uint64_t size)
{
    if (size < sizeof *h) return ERR_FORMAT;
    for (int i = 0; i < 8; i++)
        if (h->magic[i] != PROGRAM_MAGIC[i]) return ERR_FORMAT;
    if (h->version > PROGRAM_VERSION) return ERR_VERSION;
    if (size < h->file_size) return ERR_FORMAT;     // abgeschnitten
    if (size > PROG_ROOM || h->memory_size > PROG_ROOM) return ERR_MEMORY;
    return 0;
}

// Programm nach base laden, liefert die Größe oder ERR_...
static int64_t load_file(const char *name, uint64_t base)
{
    struct location l;
    struct fat_entry f;
    struct fat_cursor c;
    struct program_header h;

    int error = path_find(name, &l, &f);
    if (error) return error;
    if (f.attr & ATTR_DIR) return ERR_NOT_FOUND;

    // Erst nur den Kopf lesen, die Datei kann ja sonst was sein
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
        // fehlt oder ist unbrauchbar, dann das eingebaute
        uint8_t *dst = (uint8_t *)base;
        for (uint64_t i = 0; i < sizeof command_com; i++)
            dst[i] = command_com[i];
        return sizeof command_com;
    }
    return size;
}

// Umgebung kopieren, sie endet mit zwei Nullen. Dahinter kommt der Pfad
// des Programms
static void copy_env(char *dst, const char *src, const char *name)
{
    const unsigned max = ENV_SIZE - PATH_SIZE - 4;
    unsigned n = 0;
    while (src && (src[n] || (n > 0 && src[n - 1])) && n < max) {
        dst[n] = src[n];
        n++;
    }
    if (n == max) dst[n++] = 0;         // abgeschnitten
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
        env = own_env - PROG_SIZE;          // die des Aufrufers
    copy_env(own_env, env, name);

    level++;
    handles_break[level] = 0;
    file_inherit(level);
    int graphics = bios.graphics(0);        // das Neue beginnt mit Text
    last_code = run_user(base, (uint64_t)own_env, args, own_env);
    bios.graphics(0);
    bios.graphics(graphics);
    file_close_all(level);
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
