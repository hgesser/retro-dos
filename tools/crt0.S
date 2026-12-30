// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// crt0.S: start of every program

.section .setup, "ax"

.global _start
_start:
    b 5f                    // the file begins with the first instruction
    // Header of the program, see program.h
    .ascii "RETRODOS"
    .word 1                         // version of the format
    .word __rela_end - _start       // size of the file
    .word __bss_end - _start        // size in memory
    .word 0, 0

5:                          // x0 = parameters, x1 = environment, for dos_main
    // The program is linked for 0x200000 but may be loaded elsewhere. Move
    // initialized pointers by the difference. The entries of the list: place,
    // type (always R_AARCH64_RELATIVE), target address
    adrp x9, __rela_start
    add  x9, x9, :lo12:__rela_start
    adrp x10, __rela_end
    add  x10, x10, :lo12:__rela_end
    adrp x11, _start                // _start is at the very beginning
    sub  x11, x11, #0x200000        // difference
3:  cmp x9, x10
    b.hs 4f
    ldp x12, x13, [x9], #16
    ldr x13, [x9], #8
    add x13, x13, x11
    str x13, [x12, x11]
    b 3b

4:                          // set uninitialized variables to 0
    adrp x9, __bss_start
    add  x9, x9, :lo12:__bss_start
    adrp x10, __bss_end
    add  x10, x10, :lo12:__bss_end
1:  cmp x9, x10
    b.hs 2f
    str xzr, [x9], #8
    b 1b
2:  adrp x9, __environment          // for getenv and gettext
    str x1, [x9, :lo12:__environment]
    b dos_main              // b, not bl: x30 points to program_return

.bss
.balign 8
.global __environment
__environment:
    .skip 8
