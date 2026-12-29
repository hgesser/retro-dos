// Retro-DOS
// exec.c: Programme laden und starten

#include "bdos.h"
#include "bios.h"
#include "path.h"
#include "file.h"
#include "memory.h"

#define PROG_BASE 0x200000UL    // Platz 0, muss zu program.ld passen
#define PROG_SIZE 0x200000UL    // 2 MB je Programm, am Ende die Umgebung
                                // und darunter der Stack
#define PROG_STACK 0x10000UL    // so viel bleibt mindestens für den Stack

// eingebaut, falls A:\dos\command.com fehlt
static const uint8_t command_com[] = {
#embed "tools/command/command.com"
};

static unsigned level = 0;      // Zahl der geladenen Programme
static uint64_t last_code = 0;
static int handles_break[PROG_MAX + 1];

// Programm nach base laden, liefert die Größe, 0 = Fehler
static uint64_t load_program(const char *name, uint64_t base)
{
    struct location l;
    struct fat_entry f;

    if (path_find(name, &l, &f) == 0) {
        if (f.attr & ATTR_DIR) return 0;
        if (f.size > PROG_SIZE - PROG_STACK - ENV_SIZE) return 0;
        if (fat_read(l.volume, &f, (void *)base) != 0) return 0;
        return f.size;
    }
    if (same_name(name, "a:\\dos\\command.com")) {
        uint8_t *dst = (uint8_t *)base;
        for (uint64_t i = 0; i < sizeof command_com; i++)
            dst[i] = command_com[i];
        return sizeof command_com;
    }
    return 0;
}

// veraltete Befehle aus den Caches werfen
static void flush_code(uint64_t base, uint64_t size)
{
    asm volatile("dsb sy");
    for (uint64_t a = base; a < base + size; a += 64)
        asm volatile("dc ivac, %0" : : "r"(a));
    asm volatile("dsb sy \n ic iallu \n dsb sy \n isb");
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

// 0 = Programm lief, -1 = nicht gefunden oder kein Platz
uint64_t exec(const char *name, const char *args, const char *env)
{
    if (level >= PROG_MAX)
        return (uint64_t)-1;

    uint64_t base = PROG_BASE + level * PROG_SIZE;
    uint64_t size = load_program(name, base);
    if (size == 0)
        return (uint64_t)-1;
    flush_code(base, size);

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
