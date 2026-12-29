// Retro-DOS
// crt0.S: Anfang jedes Programms

.section .setup, "ax"

.global _start
_start:                     // x0 = Parameter, x1 = Umgebung, beide für main
    adrp x9, __bss_start
    add  x9, x9, :lo12:__bss_start
    adrp x10, __bss_end
    add  x10, x10, :lo12:__bss_end
1:  cmp x9, x10
    b.hs 2f
    str xzr, [x9], #8
    b 1b
2:  b main                  // b, nicht bl: x30 zeigt auf program_return
