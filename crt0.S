// Retro-DOS
// crt0.S: Anfang jedes Programms

.section .setup, "ax"

.global _start
_start:                     // x0 = Parameter, bleibt für main erhalten
    adrp x1, __bss_start
    add  x1, x1, :lo12:__bss_start
    adrp x2, __bss_end
    add  x2, x2, :lo12:__bss_end
1:  cmp x1, x2
    b.hs 2f
    str xzr, [x1], #8
    b 1b
2:  b main                  // b, nicht bl: x30 zeigt auf program_return
