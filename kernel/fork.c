// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// fork.c: two copies of a program, as fork() of Unix has them
//
// Only one program runs at a time, and both copies need the same addresses. So they take
// turns: the kernel stores everything that belongs to the program, and the child goes on at
// once in its place. When the child ends, the parent gets everything back and returns from
// the same call. To it, the child has done all its work in an instant

#include "core.h"
#include "file.h"
#include "fork.h"
#include "memory.h"
#include "mmu.h"
#include "path.h"
#include "program.h"

// A program that waits until its child ends. Its memory follows
struct waiting {
    struct waiting *before;
    struct frame   *place, frame;       // registers, and where they have to be
    uint64_t        stack, pid;
    int             handles_break;
    uint8_t         fp[528] __attribute__((aligned(16)));
};

static struct waiting *last[LEVELS];
static unsigned        depths[LEVELS];

void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n);      // lib.c

unsigned fork_depth_of(unsigned level)
{
    return depths[level];
}

unsigned fork_depth(void)
{
    return depths[exec_level()];
}

// Behind struct waiting there are the current directories, and then the memory
static uint8_t *paths_of(struct waiting *w)
{
    return (uint8_t *)(w + 1);
}

static uint64_t size_of_head(void)
{
    return (sizeof(struct waiting) + path_state_size() + 15) & ~15UL;
}

static uint8_t *memory_of(struct waiting *w)
{
    return (uint8_t *)w + size_of_head();
}

int fork_start(struct frame *f)
{
    static uint64_t pid = 1;            // the first program has this one
    const unsigned level = exec_level();
    const struct slot *slot = exec_slot();

    if (depths[level] == FORKS) return ERR_MEMORY;
    uint64_t size = size_of_head() + slot->size + memory_size(slot->base);
    struct waiting *w = (struct waiting *)memory_allocate_for(MEMORY_KERNEL, size);
    if (!w) return ERR_MEMORY;

    w->before = last[level];
    w->place  = f;
    w->frame  = *f;
    w->pid    = ++pid;
    w->handles_break = *exec_handles_break();
    asm volatile("mrs %0, sp_el0" : "=r"(w->stack));
    fp_save(w->fp);
    path_save(paths_of(w));
    memcpy(memory_of(w), (void *)slot->base, slot->size);
    memory_save(memory_of(w) + slot->size, slot->base);

    last[level] = w;
    depths[level]++;
    file_fork();
    f->x[0] = 0;
    f->x[1] = pid;
    return 0;
}

// The child has ended, go on with the parent
[[noreturn]] static void fork_end(struct waiting *w, uint64_t code)
{
    const unsigned level = exec_level();
    const struct slot *slot = exec_slot();

    file_end_fork();
    memory_end_fork();
    last[level] = w->before;
    depths[level]--;
    memcpy((void *)slot->base, memory_of(w), slot->size);
    mmu_code_loaded(slot->base, slot->size);
    memory_restore(memory_of(w) + slot->size, slot->base);
    path_restore(paths_of(w));

    *exec_handles_break() = w->handles_break;
    asm volatile("msr sp_el0, %0" : : "r"(w->stack));
    fp_load(w->fp);
    struct frame *f = w->place;
    *f = w->frame;
    f->x[0] = w->pid;
    f->x[1] = code;
    memory_release((uint64_t)w);
    kernel_unlock();
    resume_user(f);
}

void program_end(uint64_t code)
{
    struct waiting *w = last[exec_level()];
    if (w) fork_end(w, code);
    exit_user(code);
}
