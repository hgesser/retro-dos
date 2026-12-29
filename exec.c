// Retro-DOS
// exec.c: Programme laden und starten

#include "bdos.h"
#include "fat.h"

#define PROG_BASE 0x200000UL    // Platz 0, muss zu program.ld passen
#define PROG_SIZE 0x200000UL    // 2 MB je Programm, Stack am Ende
#define PROG_MAX  8
#define PROG_STACK 0x10000UL    // so viel bleibt mindestens für den Stack

// eingebaut, falls es auf A: kein COMMAND.COM gibt
static const uint8_t command_com[] = {
#embed "command.com"
};

static unsigned level = 0;      // Zahl der geladenen Programme
static uint64_t last_code = 0;

static int equal(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return *a == *b;
}

// Programm nach base laden, liefert die Größe, 0 = Fehler
static uint64_t load_program(const char *name, uint64_t base)
{
    struct volume *v = get_drive(0);            // vorerst immer A:
    struct fat_entry f;

    if (v && fat_find(v, name, &f) == 0) {
        if (f.size > PROG_SIZE - PROG_STACK) return 0;
        if (fat_read(v, &f, (void *)base) != 0) return 0;
        return f.size;
    }
    if (equal(name, "command.com")) {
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

// 0 = Programm lief, -1 = nicht gefunden oder kein Platz
uint64_t exec(const char *name, const char *args)
{
    if (level >= PROG_MAX)
        return (uint64_t)-1;

    uint64_t base = PROG_BASE + level * PROG_SIZE;
    uint64_t size = load_program(name, base);
    if (size == 0)
        return (uint64_t)-1;
    flush_code(base, size);

    level++;
    last_code = run_user(base, base + PROG_SIZE, args);
    level--;
    return 0;
}

uint64_t exec_code(void)
{
    return last_code;
}
