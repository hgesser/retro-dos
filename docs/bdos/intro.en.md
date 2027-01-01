# BDOS functions

[Deutsch](README.de.md)

All function numbers of Retro-DOS, MS-DOS 6.22 (`int 21h`) and CP/M (`CALL 5`). MS-DOS took
over the first numbers from CP/M, and Retro-DOS uses those of MS-DOS. Our own functions begin
at 0x100.

X = available, – = not available. Retro-DOS has {retro} functions, MS-DOS {dos} and CP/M {cpm}.

- **Retro-DOS** means the kernel (`kernel/bdos.c`). Programs for MS-DOS run in the emulator
  [`x86`](../../tools/x86/README.md), which offers many more functions of MS-DOS.
- **CP/M** means CP/M 2.2, CP/M 3 (CP/M Plus) and CP/M-86. If only one of them has a function,
  the description says so. Functions that only MP/M and other relatives have are missing. The
  manuals of CP/M count in decimal, so function 44 is 0x2C here.
- If a number means something else in CP/M than in MS-DOS, it has two rows.
- Functions that only exist in versions of MS-DOS for ROM (0x6D to 0x6F) or from Windows 95 on
  (0x70 to 0x73) are missing, except for 0x7143, which Retro-DOS uses, too.

## Differences for all functions

| | Retro-DOS | MS-DOS |
|---|---|---|
| Call | `SVC #0`, number in `x8` | `INT 21h`, number in `AH` |
| Parameters | `x0` to `x2`, addresses with 64 bits | 16-bit registers, addresses with segment and offset |
| Result | `x0`, errors are negative (`ERR_...` in [`bdos.h`](../../kernel/bdos.h)) | registers, mostly errors with the carry flag and a number in `AX` |
| File names | long names, up to 259 characters for a path | 8.3 |
| Unknown number | -1 | 0 in `AL` |

The last column of the table only contains what goes beyond this.

## Table

{table}

## Calling the functions of Retro-DOS

Programs in C use `bdos_call()`, `bdos_call2()` and `bdos_call3()` from
[`bdos.h`](../../kernel/bdos.h) or the C library. The structures are there and in
[`devices.h`](../../kernel/devices.h), [`image.h`](../../kernel/image.h),
[`log.h`](../../kernel/log.h) and [`reboot.h`](../../kernel/reboot.h). "error" is one of the
negative numbers `ERR_...`. A drive is 0 = the current one, 1 = A: and so on, only 0x0E and 0x19
count from 0 = A:.

{calls}

## Sources

The columns for MS-DOS and CP/M come from these documents:

- **MS-DOS, documented functions:** Microsoft,
  [*MS-DOS Programmer's Reference*, version 5, 1991](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/microsoft/msdos_5/Microsoft_-_MS-DOS_Programmers_Reference_1991.pdf),
  chapter 8. Section 8.4 lists the obsolete functions 18h, 1Dh, 1Eh, 20h, 61h and 63h.
- **MS-DOS, all numbers up to 6Ch:** Microsoft,
  [source code of MS-DOS 4.0, `MS_TABLE.ASM`](https://github.com/microsoft/MS-DOS/blob/main/v4.0/src/DOS/MS_TABLE.ASM),
  the table of the system calls.
- **MS-DOS, undocumented functions and versions:** Ralf Brown's Interrupt List,
  [`INT 21h`](http://www.ctyme.com/intr/int-21.htm), among others
  [37h](http://www.ctyme.com/intr/rb-2752.htm), [52h](http://www.ctyme.com/intr/rb-2983.htm),
  [53h](http://www.ctyme.com/intr/rb-2985.htm), [55h](http://www.ctyme.com/intr/rb-2989.htm),
  [60h](http://www.ctyme.com/intr/rb-3137.htm), [61h](http://www.ctyme.com/intr/rb-3138.htm),
  [63h](http://www.ctyme.com/intr/rb-3143.htm), [64h](http://www.ctyme.com/intr/rb-3148.htm),
  [69h](http://www.ctyme.com/intr/rb-3171.htm), [6Ah](http://www.ctyme.com/intr/rb-3176.htm),
  [6Bh](http://www.ctyme.com/intr/rb-3178.htm), [6Dh](http://www.ctyme.com/intr/rb-3181.htm) and
  [71h](http://www.ctyme.com/intr/rb-3194.htm).
- **CP/M 2.2:** Digital Research, *CP/M Operating System Manual*,
  [section 5, "CP/M 2 System Interface"](http://www.gaby.de/cpm/manuals/archive/cpm22htm/ch5.htm).
- **CP/M 3:** Digital Research,
  [*CP/M Plus Programmer's Guide*, April 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm_plus/CPM_Plus_Programmers_Guide_Apr83.pdf),
  section 3. According to it, 38, 39 and 41 are functions of MP/M without support in CP/M 3.
- **CP/M-86:** Digital Research,
  [*CP/M-86 System Guide*, June 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm-86/CPM-86_System_Guide_Jun83.pdf),
  functions 50 to 59.
- **Comparison of all versions of CP/M:** John Elliott,
  [*BDOS system calls*](https://www.seasip.info/Cpm/bdos.html).

There was no list by Microsoft for exactly version 6.22. The column relies on the manual of
version 5 and on the versions in the Interrupt List ("DOS 4.0+" and the like).

## Keeping it up to date

This page is generated, do not edit it. A new function of the kernel needs a block in
[`functions.txt`](functions.txt), then call `make docs`. It reports functions that are in
`kernel/bdos.c` but not in the table, or the other way round.
