OUTPUT_FORMAT("elf64-littleaarch64")
ENTRY(_start)

SECTIONS {
  . = 0x200000;

  .setup  : { KEEP(*(.setup)) }
  .text   : { *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .data   : { *(.data .data.* .got .got.plt) }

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
  /DISCARD/ : { *(.interp .dynamic .dynsym .dynstr .hash .gnu.hash) }
}
