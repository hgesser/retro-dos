// Retro-DOS
// start.S

.section .setup, "ax"

.global _start
.extern main

_start:
	mrs x0, mpidr_el1
	and x0, x0, #255
	cbnz x0, sleep        // use only one core

    // Prepare the change from EL2 to EL1
    mov x0, #(1 << 31)      // bit RW: EL1 runs in 64 bits
    msr hcr_el2, x0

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
    isb

    // Set up the stack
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

