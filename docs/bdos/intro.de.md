# BDOS-Funktionen

[English](README.md)

Alle Funktionsnummern von Retro-DOS, MS-DOS 6.22 (`int 21h`) und CP/M (`CALL 5`). MS-DOS hat
die ersten Nummern von CP/M übernommen, und Retro-DOS benutzt die von MS-DOS. Unsere eigenen
Funktionen beginnen bei 0x100.

X = enthalten, – = nicht enthalten. Retro-DOS hat {retro} Funktionen, MS-DOS {dos} und CP/M {cpm}.

- **Retro-DOS** meint den Kernel (`kernel/bdos.c`). Programme für MS-DOS laufen im Emulator
  [`x86`](../../tools/x86/README.md), der viele weitere Funktionen von MS-DOS anbietet.
- **CP/M** meint CP/M 2.2, CP/M 3 (CP/M Plus) und CP/M-86. Hat nur eines davon die Funktion,
  steht das in der Erklärung. Funktionen, die es nur in MP/M und anderen Verwandten gibt,
  fehlen. Die Handbücher von CP/M zählen dezimal, Funktion 44 ist hier also 0x2C.
- Bedeutet eine Nummer in CP/M etwas anderes als in MS-DOS, hat sie zwei Zeilen.
- Funktionen, die es nur in den ROM-Versionen von MS-DOS (0x6D bis 0x6F) oder erst ab
  Windows 95 (0x70 bis 0x73) gibt, fehlen, bis auf 0x7143, das auch Retro-DOS benutzt.

## Unterschiede bei allen Funktionen

| | Retro-DOS | MS-DOS |
|---|---|---|
| Aufruf | `SVC #0`, Nummer in `x8` | `INT 21h`, Nummer in `AH` |
| Parameter | `x0` bis `x2`, Adressen mit 64 Bit | 16-Bit-Register, Adressen aus Segment und Offset |
| Ergebnis | `x0`, Fehler sind negativ (`ERR_...` in [`bdos.h`](../../kernel/bdos.h)) | Register, Fehler meistens mit Carry-Flag und einer Nummer in `AX` |
| Dateinamen | lange Namen, ein Pfad hat bis zu 259 Zeichen | 8.3 |
| Unbekannte Nummer | -1 | 0 in `AL` |

In der letzten Spalte der Tabelle steht nur, was darüber hinausgeht.

## Tabelle

{table}

## Aufruf der Funktionen von Retro-DOS

Programme in C benutzen `bdos_call()`, `bdos_call2()` und `bdos_call3()` aus
[`bdos.h`](../../kernel/bdos.h) oder die C-Bibliothek. Die Strukturen stehen dort und in
[`devices.h`](../../kernel/devices.h), [`image.h`](../../kernel/image.h),
[`log.h`](../../kernel/log.h) und [`reboot.h`](../../kernel/reboot.h). „error“ ist eine der
negativen Zahlen `ERR_...`. Bei Laufwerken bedeutet 0 das aktuelle, 1 = A: und so weiter, nur
0x0E und 0x19 zählen ab 0 = A:.

{calls}

## Quellen

Die Spalten zu MS-DOS und CP/M beruhen auf diesen Dokumenten:

- **MS-DOS, dokumentierte Funktionen:** Microsoft,
  [*MS-DOS Programmer's Reference*, Version 5, 1991](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/microsoft/msdos_5/Microsoft_-_MS-DOS_Programmers_Reference_1991.pdf),
  Kapitel 8. Abschnitt 8.4 nennt die veralteten Funktionen 18h, 1Dh, 1Eh, 20h, 61h und 63h.
- **MS-DOS, alle Nummern bis 6Ch:** Microsoft,
  [Quelltext von MS-DOS 4.0, `MS_TABLE.ASM`](https://github.com/microsoft/MS-DOS/blob/main/v4.0/src/DOS/MS_TABLE.ASM),
  die Tabelle der Systemaufrufe.
- **MS-DOS, undokumentierte Funktionen und Versionen:** Ralf Brown's Interrupt List,
  [`INT 21h`](http://www.ctyme.com/intr/int-21.htm), unter anderem
  [37h](http://www.ctyme.com/intr/rb-2752.htm), [52h](http://www.ctyme.com/intr/rb-2983.htm),
  [53h](http://www.ctyme.com/intr/rb-2985.htm), [55h](http://www.ctyme.com/intr/rb-2989.htm),
  [60h](http://www.ctyme.com/intr/rb-3137.htm), [61h](http://www.ctyme.com/intr/rb-3138.htm),
  [63h](http://www.ctyme.com/intr/rb-3143.htm), [64h](http://www.ctyme.com/intr/rb-3148.htm),
  [69h](http://www.ctyme.com/intr/rb-3171.htm), [6Ah](http://www.ctyme.com/intr/rb-3176.htm),
  [6Bh](http://www.ctyme.com/intr/rb-3178.htm), [6Dh](http://www.ctyme.com/intr/rb-3181.htm) und
  [71h](http://www.ctyme.com/intr/rb-3194.htm).
- **CP/M 2.2:** Digital Research, *CP/M Operating System Manual*,
  [Abschnitt 5, „CP/M 2 System Interface“](http://www.gaby.de/cpm/manuals/archive/cpm22htm/ch5.htm).
- **CP/M 3:** Digital Research,
  [*CP/M Plus Programmer's Guide*, April 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm_plus/CPM_Plus_Programmers_Guide_Apr83.pdf),
  Abschnitt 3. Danach sind 38, 39 und 41 Funktionen von MP/M, die CP/M 3 nicht unterstützt.
- **CP/M-86:** Digital Research,
  [*CP/M-86 System Guide*, Juni 1983](https://ftp.mirrorservice.org/sites/www.bitsavers.org/pdf/digitalResearch/cpm-86/CPM-86_System_Guide_Jun83.pdf),
  Funktionen 50 bis 59.
- **Vergleich aller Versionen von CP/M:** John Elliott,
  [*BDOS system calls*](https://www.seasip.info/Cpm/bdos.html).

Eine Liste von Microsoft für genau die Version 6.22 lag nicht vor. Die Spalte stützt sich auf
das Handbuch zu Version 5 und die Versionsangaben der Interrupt List („DOS 4.0+“ und ähnlich).

## Aktuell halten

Diese Seite wird erzeugt, bitte nicht bearbeiten. Eine neue Funktion des Kernels braucht einen
Block in [`functions.txt`](functions.txt), danach `make docs` aufrufen. Das meldet Funktionen,
die in `kernel/bdos.c` stehen, aber nicht in der Tabelle, und umgekehrt.
