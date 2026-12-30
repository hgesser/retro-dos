/* SPDX-License-Identifier: GPL-2.0-or-later */
OUTPUT_FORMAT("elf64-littleaarch64")
ENTRY(_start)

SECTIONS {
  . = 0x200000;

  .setup  : { KEEP(*(.setup)) }
  .text   : { *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  /* ALIGN fills up the file. The list below is missing if a program has no such
     places, and then the size in the header would be too large by some bytes */
  .data   : { *(.data .data.* .got .got.plt) . = ALIGN(8);
            /* constructors of C++, start.c calls them */
            __init_start = .;
            KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*)))
            KEEP(*(.init_array))
            __init_end = .; }

  /* List of the places with fixed addresses, crt0.S adjusts them */
  .rela.dyn ALIGN(8) : {
    __rela_start = .;
    *(.rela .rela.*)
    __rela_end = .;
  }

  .bss ALIGN(16) : {
    __bss_start = .;
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(16);
    __bss_end = .;
  }

  /* only needed when loading libraries at run time */
  /DISCARD/ : { *(.interp .dynamic .dynsym .dynstr .hash .gnu.hash)
                /* destructors of global objects in C++ are not called */
                *(.fini_array .fini_array.*) }
}
