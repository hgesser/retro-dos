/* SPDX-License-Identifier: GPL-2.0-or-later */
OUTPUT_FORMAT("elf64-littleaarch64")
ENTRY(_start)

SECTIONS {
  . = 0x80000;

  __code_start = .;
  .setup  : { KEEP(*(.setup)) }
  .text   : { *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }

  . = ALIGN(4096);
  __code_end = .;
  .data   : { *(.data .data.*) }

  .bss ALIGN(16) : {
    __bss_start = .;
    *(.bss)
    *(COMMON)
    /* What devices read and write themselves, see mmu.h */
    . = ALIGN(4096);
    __devices_start = .;
    *(.bss.devices)
    . = ALIGN(4096);
    __devices_end = .;
    *(.bss.*)
    . = ALIGN(16);
    __bss_end = .;
  }

  /* Stack of the kernel, grows downwards */
  .stack (NOLOAD) : {
    . = ALIGN(16);
    . += 0x40000;
    __stack_end = .;
  }

  __end = .;
  ASSERT(__end <= 0x200000, "The kernel overlaps the programs, see exec.c")
}

