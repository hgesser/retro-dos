// Retro-DOS
// start.S

.section .setup, "ax"

.global _start
.extern main

_start:
	mrs x0, mpidr_el1
	and x0, x0, #255
	cbnz x0, sleep        // nur einen Core benutzen

    // Wechsel von EL2 nach EL1 vorbereiten
    mov x0, #(1 << 31)      // Bit RW: EL1 läuft in 64 Bit
    msr hcr_el2, x0

    mov x0, #0x33FF         // Gleitkomma-Befehle nicht nach EL2 melden
    msr cptr_el2, x0

    ldr x0, =0x30D01800     // Befehls-Cache an, MMU und Daten-Cache folgen in mmu.c
    msr sctlr_el1, x0

    mov x0, #0x3C5          // Ziel: EL1 mit eigenem Stack, Interrupts gesperrt
    msr spsr_el2, x0
    adr x0, el1_start       // dort geht es weiter
    msr elr_el2, x0
    eret

el1_start:
    ic  iallu               // alten Inhalt des Befehls-Cache verwerfen
    dsb nsh
    isb

    // Gleitkomma einschalten, für die Programme. Der Kernel rechnet nur
    // mit ganzen Zahlen und lässt die Register v0 bis v31 in Ruhe
    mov x0, #(3 << 20)
    msr cpacr_el1, x0
    isb

    // Vektortabelle eintragen
    ldr x0, =vectors
    msr vbar_el1, x0
    isb

    // Stack einrichten
    mov sp, #0x80000

    ldr x0, =__bss_start
    ldr x1, =__bss_end

clear_bss:
    cmp x0, x1
    b.hs clear_bss_end
    str xzr, [x0], #8
    b clear_bss
clear_bss_end:

    bl main

sleep:
    wfe
    b sleep

