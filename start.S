// Retro-DOS
// start.S

.section .setup, "ax"

.global _start
.extern main

_start:
	mrs x0, mpidr_el1
	and x0, x0, #255
	cbnz x0, sleep        // nur einen Core benutzen

    // Befehls-Cache einschalten
    ic  iallu               // alten Inhalt verwerfen
    dsb nsh
    isb
    mrs x0, sctlr_el2
    orr x0, x0, #(1 << 12)  // Bit I
    msr sctlr_el2, x0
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

