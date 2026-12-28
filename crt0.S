// Retro-DOS
// crt0.S: Anfang jedes Programms

.section .setup, "ax"

.global _start
_start:
    ldr x0, =__bss_start
    ldr x1, =__bss_end
1:  cmp x0, x1
    b.hs 2f
    str xzr, [x0], #8
    b 1b
2:  b main                  // b, nicht bl: x30 zeigt auf program_return
