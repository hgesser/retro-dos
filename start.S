// 1. Nur einen Kern weiterlaufen lassen: Die Kernnummer steht in den
//    unteren Bits von MPIDR_EL1. Alle Kerne außer 0 landen in einer
//    wfe-Schleife.
// 2. Warten, bis der UART bereit ist: Der PL011 liegt beim Pi 4 ab
//    0xFE201000. Im Flag-Register (Offset 0x18) bedeutet Bit 5, dass der
//    Sendepuffer voll ist.
// 3. Ein Zeichen schreiben: Es kommt ins Datenregister (Offset 0x00).
// 4. Anhalten: wieder in einer wfe-Schleife.


.global _start

_start:
	mrs x0, mpidr_el1
	and x0, x0, #255
	cbnz x0, sleep        // nur einen Core benutzen

    // Stack einrichten
    mov sp, #0x80000

    // puts testen
    adr x0, msg
    bl puts
    //mov w0, #'B'
    //bl putc


sleep:
    wfe
    b sleep



putc:
    // Warten, bis ich schreiben darf
    ldr x1, =0xFE201000
waitbuf:
    ldr w2, [x1, #0x18]   // Flag-Register lesen
    tbnz w2, #5, waitbuf
writeone:
    str w0, [x1, #0x00]   // Daten-Register
    ret


puts:
    // String schreiben
    mov x19, x0
    stp x19, x30, [sp, #-16]!

puts_loop:
    ldrb w0, [x19], #1
    cbz w0, puts_done
    bl putc
    b puts_loop

puts_done:
    ldp x19, x30, [sp], #16
    ret



msg: .asciz "Retro DOS\r\n"

