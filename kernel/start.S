// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// start.S

.section .setup, "ax"

.global _start
.extern main

_start:
    mov x21, x0           // address of the device tree, see devicetree.c
	mrs x0, mpidr_el1
	and x0, x0, #0xFFFF   // the Pi 4 numbers its cores in bits 0-7, the Pi 5 in
	cbnz x0, sleep        // bits 8-15. One core boots, core 1 follows at core_entry

    // First sign of life on the Pi 5, see early_port below: 1 = started, 2 = in
    // EL1, 3 = variables cleared. x19 = serial port, 0 = none
    bl  early_port
    mov w0, #'1'
    bl  early_mark

    // Prepare the change from EL2 to EL1
    mov x0, #(1 << 31)      // bit RW: EL1 runs in 64 bits
    msr hcr_el2, x0
    isb                     // changes the meaning of cptr_el2
    msr cntvoff_el2, xzr    // CNTVCT_EL0 is the counter without an offset

    mov x0, #0x33FF         // do not report floating-point instructions to EL2
    msr cptr_el2, x0

    ldr x0, =0x30D01800     // instruction cache on, MMU and data cache follow
                            // in mmu.c
    msr sctlr_el1, x0

    mov x0, #0x3C5          // target: EL1 with its own stack, interrupts masked
    msr spsr_el2, x0
    adr x0, el1_start       // execution continues there
    msr elr_el2, x0
    eret

el1_start:
    ic  iallu               // discard the old content of the instruction cache
    dsb nsh
    isb

    // Turn on floating point, for the programs. The kernel only calculates with
    // integers and leaves registers v0 to v31 alone
    mov x0, #(3 << 20)
    msr cpacr_el1, x0

    // Let the programs read the counter CNTVCT_EL0, for measuring short times
    mov x0, #2
    msr cntkctl_el1, x0
    isb

    // Set the vector table
    ldr x0, =vectors
    msr vbar_el1, x0
    msr tpidr_el1, xzr      // the number of this core, see core.h
    isb

    mov w0, #'2'
    bl  early_mark

    // Set up the stack. It must not be below 0x80000, on the Pi 5 that memory
    // belongs to a part of the firmware that keeps running
    ldr x0, =__stack_end
    mov sp, x0

    ldr x0, =__bss_start
    ldr x1, =__bss_end

clear_bss:
    cmp x0, x1
    b.hs clear_bss_end
    str xzr, [x0], #8
    b clear_bss
clear_bss_end:
    ldr x0, =device_tree
    str x21, [x0]

    mov w0, #'3'
    bl  early_mark

    bl main

sleep:
    wfe
    b sleep

// ---- Core 1 ----

// The firmware starts it here, in EL2 on all models. On the Pi 4 that happens before the
// MMU is on, so wait for core_prepare(). Until our MMU is on, too, there is no cache
.global core_entry
core_entry:
    ldr x20, =core_start
1:  ldr x0, [x20, #24]      // ready
    cbnz x0, 2f
    wfe
    b 1b
2:  dsb sy

    ldr x0, =0x30D01800     // as above for core 0
    msr sctlr_el1, x0
    mrs x0, CurrentEL
    cmp x0, #(2 << 2)
    b.ne core_el1
    mov x0, #(1 << 31)
    msr hcr_el2, x0
    isb
    msr cntvoff_el2, xzr
    mov x0, #0x33FF
    msr cptr_el2, x0
    mov x0, #0x3C5
    msr spsr_el2, x0
    adr x0, core_el1
    msr elr_el2, x0
    eret

core_el1:
    ic  iallu
    dsb nsh
    isb
    mov x0, #(3 << 20)
    msr cpacr_el1, x0
    mov x0, #2
    msr cntkctl_el1, x0
    ldr x0, =vectors
    msr vbar_el1, x0
    mov x0, #1
    msr tpidr_el1, x0

    // The tables and the caches are in use already, only switch them on here, too
    ldp x0, x1, [x20]
    ldr x2, [x20, #16]
    msr mair_el1, x0
    msr tcr_el1, x1
    msr ttbr0_el1, x2
    isb
    tlbi vmalle1
    dsb nsh
    isb
    mrs x0, sctlr_el1
    mov x1, #5              // MMU and data cache
    orr x0, x0, x1
    msr sctlr_el1, x0
    isb

    ldr x0, =core_stack + 0x20000
    mov sp, x0
    bl  core_main
    b   sleep

// ---- Early messages on the Pi 5 ----

// The firmware has switched on the port at GPIO 14/15 and has told its address:
// "RP1_UART 0000001c00030000". Check whether it is really there. If not, the
// access raises an exception, and early_vectors skips the instruction
.equ CORTEX_A76, 0xD0B

early_port:
    mov  x19, #0
    mrs  x0, midr_el1
    ubfx x0, x0, #4, #12
    cmp  x0, #CORTEX_A76
    b.ne 1f
    ldr  x0, =early_vectors
    msr  vbar_el2, x0
    isb
    ldr  x0, =0x1C00030000
    mov  w1, #0
    ldr  w1, [x0, #0x30]    // control register: bit 0 = switched on
    dsb  sy
    isb
    cmn  w1, #1             // all ones = nothing there
    b.eq 1f
    tbz  w1, #0, 1f
    mov  x19, x0
1:  ret

// Print the character in w0
early_mark:
    cbz  x19, 1f
    str  w0, [x19]
1:  ret

.balign 0x800
early_vectors:
    .skip 0x200             // exceptions from EL2 itself start here
    mrs  x2, elr_el2
    add  x2, x2, #4
    msr  elr_el2, x2
    eret
