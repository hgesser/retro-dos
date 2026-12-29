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
    /* Was Geräte selbst lesen und schreiben, siehe mmu.h */
    . = ALIGN(4096);
    __devices_start = .;
    *(.bss.devices)
    . = ALIGN(4096);
    __devices_end = .;
    *(.bss.*)
    . = ALIGN(16);
    __bss_end = .;
  }

  __end = .;
}

