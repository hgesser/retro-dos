// Retro-DOS
// vectors.S

.section .text

.macro VECTOR nr
    .balign 0x80            // jeder Eintrag 128 Bytes
    mov x0, #\nr
    b   exc_entry
.endm

.balign 0x800
.global vectors
vectors:
    VECTOR 0
    VECTOR 1
    VECTOR 2
    VECTOR 3
    VECTOR 4
    VECTOR 5
    VECTOR 6
    VECTOR 7
    VECTOR 8
    VECTOR 9
    VECTOR 10
    VECTOR 11
    VECTOR 12
    VECTOR 13
    VECTOR 14
    VECTOR 15

exc_entry:
    mrs x1, esr_el1         // Ursache
    mrs x2, elr_el1         // Rücksprungadresse
    mrs x3, far_el1         // betroffene Speicheradresse
    bl  exception
stop:
    wfe
    b   stop

