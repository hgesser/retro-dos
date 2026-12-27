// Retro-DOS
// start.S

.global _start
.extern kmain

_start:
	mrs x0, mpidr_el1
	and x0, x0, #255
	cbnz x0, sleep        // nur einen Core benutzen

    // Stack einrichten
    mov sp, #0x80000

    bl kmain

sleep:
    wfe
    b sleep

