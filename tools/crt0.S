// Retro-DOS
// crt0.S: Anfang jedes Programms

.section .setup, "ax"

.global _start
_start:
    b 5f                    // die Datei beginnt mit dem ersten Befehl
    // Kopf des Programms, siehe program.h
    .ascii "RETRODOS"
    .word 1                         // Version des Formats
    .word __rela_end - _start       // Größe der Datei
    .word __bss_end - _start        // Größe im Speicher
    .word 0, 0

5:                          // x0 = Parameter, x1 = Umgebung, für dos_main
    // Gelinkt ist das Programm für 0x200000, geladen vielleicht woanders.
    // Vorbelegte Zeiger um den Unterschied verschieben. Die Einträge
    // der Liste: Stelle, Art (immer R_AARCH64_RELATIVE), Zieladresse
    adrp x9, __rela_start
    add  x9, x9, :lo12:__rela_start
    adrp x10, __rela_end
    add  x10, x10, :lo12:__rela_end
    adrp x11, _start                // _start liegt ganz am Anfang
    sub  x11, x11, #0x200000        // Unterschied
3:  cmp x9, x10
    b.hs 4f
    ldp x12, x13, [x9], #16
    ldr x13, [x9], #8
    add x13, x13, x11
    str x13, [x12, x11]
    b 3b

4:                          // nicht vorbelegte Variablen auf 0 setzen
    adrp x9, __bss_start
    add  x9, x9, :lo12:__bss_start
    adrp x10, __bss_end
    add  x10, x10, :lo12:__bss_end
1:  cmp x9, x10
    b.hs 2f
    str xzr, [x9], #8
    b 1b
2:  b dos_main              // b, nicht bl: x30 zeigt auf program_return
