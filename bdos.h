// Retro-DOS
// bdos.h

#pragma once
#include <stdint.h>

// Reihenfolge muss zu vectors.S passen
struct frame {
    uint64_t x[31];
    uint64_t elr;
    uint64_t spsr;
    uint64_t pad;           // Stack bleibt durch 16 teilbar
};

void bdos(struct frame *f);
void bdos_init(void);

// Laufwerk 0 = A:, 1 = B:, ...; Ergebnis 0 = nicht vorhanden
struct volume;
struct volume *get_drive(int drive);

// Aufruf aus einem Programm: Nummer in x8, Parameter in x0
static inline uint64_t bdos_call(uint64_t nr, uint64_t arg)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8) : "memory");
    return x0;
}

// dasselbe mit zwei Parametern, x0 und x1
static inline uint64_t bdos_call2(uint64_t nr, uint64_t arg0, uint64_t arg1)
{
    register uint64_t x8 asm("x8") = nr;
    register uint64_t x0 asm("x0") = arg0;
    register uint64_t x1 asm("x1") = arg1;
    asm volatile("svc #0" : "+r"(x0) : "r"(x8), "r"(x1) : "memory");
    return x0;
}

uint64_t run_user(uint64_t entry, uint64_t stack_top, const char *args);
uint64_t exec(const char *name, const char *args);
uint64_t exec_code(void);
[[noreturn]] void exit_user(uint64_t code);

