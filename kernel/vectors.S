// Retro-DOS
// SPDX-License-Identifier: GPL-2.0-or-later
// vectors.S

.section .text

.macro VECTOR nr
    .balign 0x80            // 128 bytes per entry
    sub sp, sp, #272        // room for struct frame
    stp x0, x1, [sp]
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
    stp x2,  x3,  [sp, #16]
    stp x4,  x5,  [sp, #32]
    stp x6,  x7,  [sp, #48]
    stp x8,  x9,  [sp, #64]
    stp x10, x11, [sp, #80]
    stp x12, x13, [sp, #96]
    stp x14, x15, [sp, #112]
    stp x16, x17, [sp, #128]
    stp x18, x19, [sp, #144]
    stp x20, x21, [sp, #160]
    stp x22, x23, [sp, #176]
    stp x24, x25, [sp, #192]
    stp x26, x27, [sp, #208]
    stp x28, x29, [sp, #224]
    mrs x1, elr_el1         // return address
    mrs x2, spsr_el1        // processor state
    stp x30, x1,  [sp, #240]
    str x2,       [sp, #256]

    mov x1, sp              // second parameter: struct frame *
    bl  exception

exc_return:
    ldr x2,       [sp, #256]
    ldp x30, x1,  [sp, #240]
    msr spsr_el1, x2
    msr elr_el1, x1
    ldp x2,  x3,  [sp, #16]
    ldp x4,  x5,  [sp, #32]
    ldp x6,  x7,  [sp, #48]
    ldp x8,  x9,  [sp, #64]
    ldp x10, x11, [sp, #80]
    ldp x12, x13, [sp, #96]
    ldp x14, x15, [sp, #112]
    ldp x16, x17, [sp, #128]
    ldp x18, x19, [sp, #144]
    ldp x20, x21, [sp, #160]
    ldp x22, x23, [sp, #176]
    ldp x24, x25, [sp, #192]
    ldp x26, x27, [sp, #208]
    ldp x28, x29, [sp, #224]
    ldp x0,  x1,  [sp]
    add sp, sp, #272
    eret


// resume_user(frame): back to a program whose registers are there
.global resume_user
resume_user:
    mov sp, x0
    b   exc_return

// fp_save(to), fp_load(from): the floating-point registers, for fork.c
.global fp_save, fp_load
fp_save:
    stp q0, q1, [x0, #0]
    stp q2, q3, [x0, #32]
    stp q4, q5, [x0, #64]
    stp q6, q7, [x0, #96]
    stp q8, q9, [x0, #128]
    stp q10, q11, [x0, #160]
    stp q12, q13, [x0, #192]
    stp q14, q15, [x0, #224]
    stp q16, q17, [x0, #256]
    stp q18, q19, [x0, #288]
    stp q20, q21, [x0, #320]
    stp q22, q23, [x0, #352]
    stp q24, q25, [x0, #384]
    stp q26, q27, [x0, #416]
    stp q28, q29, [x0, #448]
    stp q30, q31, [x0, #480]
    mrs x1, fpcr
    mrs x2, fpsr
    str x1, [x0, #512]
    str x2, [x0, #520]
    ret
fp_load:
    ldp q0, q1, [x0, #0]
    ldp q2, q3, [x0, #32]
    ldp q4, q5, [x0, #64]
    ldp q6, q7, [x0, #96]
    ldp q8, q9, [x0, #128]
    ldp q10, q11, [x0, #160]
    ldp q12, q13, [x0, #192]
    ldp q14, q15, [x0, #224]
    ldp q16, q17, [x0, #256]
    ldp q18, q19, [x0, #288]
    ldp q20, q21, [x0, #320]
    ldp q22, q23, [x0, #352]
    ldp q24, q25, [x0, #384]
    ldp q26, q27, [x0, #416]
    ldp q28, q29, [x0, #448]
    ldp q30, q31, [x0, #480]
    ldr x1, [x0, #512]
    ldr x2, [x0, #520]
    msr fpcr, x1
    msr fpsr, x2
    ret


// run_user(start address, end of stack, parameters, environment): start a
// program in EL0, returns with its exit code after it has ended
.global run_user
run_user:
    stp x29, x30, [sp, #-112]!   // registers that C wants to keep
    stp x19, x20, [sp, #16]
    stp x21, x22, [sp, #32]
    stp x23, x24, [sp, #48]
    stp x25, x26, [sp, #64]
    stp x27, x28, [sp, #80]
    ldr x6, =kernel_sp          // every core has its own
    mrs x5, tpidr_el1
    add x6, x6, x5, lsl #3
    ldr x4, [x6]                // old stack position
    mrs x5, sp_el0              // stack of the waiting program
    stp x4, x5, [sp, #96]

    // The floating-point registers, too, they belong to the waiting program
    sub sp, sp, #528
    stp q0,  q1, [sp, #0]
    stp q2,  q3, [sp, #32]
    stp q4,  q5, [sp, #64]
    stp q6,  q7, [sp, #96]
    stp q8,  q9, [sp, #128]
    stp q10, q11, [sp, #160]
    stp q12, q13, [sp, #192]
    stp q14, q15, [sp, #224]
    stp q16, q17, [sp, #256]
    stp q18, q19, [sp, #288]
    stp q20, q21, [sp, #320]
    stp q22, q23, [sp, #352]
    stp q24, q25, [sp, #384]
    stp q26, q27, [sp, #416]
    stp q28, q29, [sp, #448]
    stp q30, q31, [sp, #480]
    mrs x4, fpcr
    mrs x5, fpsr
    str x4, [sp, #512]
    str x5, [sp, #520]
    msr fpcr, xzr               // the new one starts with normal rounding
    msr fpsr, xzr

    mov x4, sp
    str x4, [x6]

    msr sp_el0, x1              // stack of the new program
    msr elr_el1, x0             // execution starts there
    mov x4, #0x3C0              // target: EL0, interrupts masked
    msr spsr_el1, x4
    mov x0, x2                  // parameters for the program
    mov x1, x3                  // its environment variables
    adr x30, program_return     // target of return in the program
    eret

// still runs in EL0: return becomes function 4Ch
program_return:
    mov x8, #0x4C
    svc #0

// exit_user(code): back to the caller of run_user
.global exit_user
exit_user:
    ldr x2, =kernel_sp
    mrs x4, tpidr_el1
    add x2, x2, x4, lsl #3
    ldr x3, [x2]
    mov sp, x3
    ldp q0,  q1, [sp, #0]
    ldp q2,  q3, [sp, #32]
    ldp q4,  q5, [sp, #64]
    ldp q6,  q7, [sp, #96]
    ldp q8,  q9, [sp, #128]
    ldp q10, q11, [sp, #160]
    ldp q12, q13, [sp, #192]
    ldp q14, q15, [sp, #224]
    ldp q16, q17, [sp, #256]
    ldp q18, q19, [sp, #288]
    ldp q20, q21, [sp, #320]
    ldp q22, q23, [sp, #352]
    ldp q24, q25, [sp, #384]
    ldp q26, q27, [sp, #416]
    ldp q28, q29, [sp, #448]
    ldp q30, q31, [sp, #480]
    ldr x4, [sp, #512]
    ldr x5, [sp, #520]
    msr fpcr, x4
    msr fpsr, x5
    add sp, sp, #528
    ldp x4, x5, [sp, #96]
    str x4, [x2]                // get the old kernel_sp back
    msr sp_el0, x5
    ldp x19, x20, [sp, #16]
    ldp x21, x22, [sp, #32]
    ldp x23, x24, [sp, #48]
    ldp x25, x26, [sp, #64]
    ldp x27, x28, [sp, #80]
    ldp x29, x30, [sp], #112
    ret                         // x0 is still the code

.section .bss
.balign 8
kernel_sp:
    .skip 2 * 8             // CORES, see core.h
