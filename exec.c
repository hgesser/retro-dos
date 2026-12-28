// Retro-DOS
// exec.c: Programme laden und starten

#include "bdos.h"

#define PROG_BASE 0x200000UL    // Platz 0, muss zu program.ld passen
#define PROG_SIZE 0x200000UL    // 2 MB je Programm, Stack am Ende
#define PROG_MAX  8

static const uint8_t command_com[] = {
#embed "command.com"
};
static const uint8_t hello_com[] = {
#embed "hello.com"
};

// Ersatz für ein Dateisystem
static const struct file {
    const char    *name;
    const uint8_t *data;
    uint64_t       size;
} files[] = {
    { "command.com", command_com, sizeof command_com },
    { "hello.com",   hello_com,   sizeof hello_com   },
};

static unsigned level = 0;      // Zahl der geladenen Programme
static uint64_t last_code = 0;

static int equal(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

static void load_program(uint64_t base, const uint8_t *image, uint64_t size)
{
    uint8_t *dst = (uint8_t *)base;
    for (uint64_t i = 0; i < size; i++)
        dst[i] = image[i];

    // veraltete Befehle aus den Caches werfen
    asm volatile("dsb sy");
    for (uint64_t a = base; a < base + size; a += 64)
        asm volatile("dc ivac, %0" : : "r"(a));
    asm volatile("dsb sy \n ic iallu \n dsb sy \n isb");
}

// 0 = Programm lief, -1 = nicht gefunden oder kein Platz
uint64_t exec(const char *name, const char *args)
{
    if (level >= PROG_MAX)
        return (uint64_t)-1;

    for (unsigned i = 0; i < sizeof files / sizeof files[0]; i++) {
        if (!equal(name, files[i].name))
            continue;
        uint64_t base = PROG_BASE + level * PROG_SIZE;
        load_program(base, files[i].data, files[i].size);
        level++;
        last_code = run_user(base, base + PROG_SIZE, args);
        level--;
        return 0;
    }
    return (uint64_t)-1;
}

uint64_t exec_code(void)
{
    return last_code;
}
