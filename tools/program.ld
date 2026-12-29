OUTPUT_FORMAT("elf64-littleaarch64")
ENTRY(_start)

SECTIONS {
  . = 0x200000;

  .setup  : { KEEP(*(.setup)) }
  .text   : { *(.text .text.*) }
  .rodata : { *(.rodata .rodata.*) }
  .data   : { *(.data .data.*) }

  .bss ALIGN(16) : {
    __bss_start = .;
    *(.bss .bss.*)
    *(COMMON)
    . = ALIGN(16);
    __bss_end = .;
  }
}
