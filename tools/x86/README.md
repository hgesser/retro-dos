# x86: programs for MS-DOS

`x86 program [parameters]` runs a `.com` or `.exe` file for MS-DOS. COMMAND.COM
does this on its own as soon as the kernel reports that a program was not made for
Retro-DOS. The header of the file decides about `.com` or `.exe`, not the name.

| File | Task |
|---|---|
| `cpu.c` | the processor: an 80386 without paging |
| `main.c` | loads the program, relocates `.exe` files, creates the PSP |
| `memory.c` | the 640 KB with control blocks as in MS-DOS |
| `dos.c` | `int 21h`, translates calls for the BDOS |
| `files.c` | handles, short names, searching for files |
| `video.c` | the text screen: `int 10h` and the memory at `B800h` |
| `bios.c` | the other interrupts, clock, keyboard |
| `timer.c` | the timer chip: ports `40h` to `43h` and `61h` |
| `dpmi.c` | protected mode: `int 31h`, memory above 1 MB |

## How it works

The emulator is a normal program with 1 MB of memory for the x86 program. All
interrupt vectors point to segment `F000h`. For every interrupt there is the
instruction `F1h` with a number, which calls our C code, and an `IRET`. Programs can
therefore change vectors and call the old routine as usual.

If the program starts another one (`int 21h`, function `4Bh`), that runs in an
emulator of its own, or directly if it was made for Retro-DOS.

A program that only prints text uses our console like all the others. As soon as it
writes to the screen memory or moves the cursor through the BIOS, it gets a screen
with 80 x 25 characters in the upper part of the console. The memory is compared
regularly with what is visible, and the differences are printed as ANSI sequences.
So it also works through the serial port.

Programs may give characters new images, through the BIOS or in the memory of the VGA
card. The kernel shows them on the screen (BDOS function 107h). A terminal cannot, so
the serial port sends the character that looks most similar.

Files with long names appear with their short ones, such as `LONGNA~1.TXT`.

We claim to be MS-DOS 6.22. Some programs, such as the COMMAND.COM of MS-DOS, only
run with their own version. `set DOSVER=5.0` changes the one we report.

Many tools of FreeDOS work, such as XCOPY, MOVE, FC, FIND and SORT, also 4DOS. Some
files from the drive Z: of DOSBox have only 21 bytes, such as TREE.COM. They call
code inside DOSBox, so they cannot run here.

The COMMAND.COM of MS-DOS 6.22 works. If it starts itself or another program, that
runs in an emulator of its own. `COMSPEC` then points to this COMMAND.COM.

## Protected mode

Programs with a DOS extender, for example those made with DJGPP, ask for a DPMI host
(`int 2Fh`, function 1687h). Usually this is `CWSDPMI.EXE`, here `x86` does it itself,
so nothing has to be started before. It offers version 0.9 with 16 and 32 bits and up
to 64 MB of memory.

In protected mode only the instructions of the program run. Interrupts it does not
handle itself go back to real mode and there to `dos.c` and `bios.c` as usual. Limits
of segments and privileges are not checked. An access to memory that does not exist
is an exception the program can handle.

## What is missing

- Graphics, `x86` points this out. Text modes with other sizes than 80 x 25
- Mouse, sound, printer and serial port. The latter two swallow everything
- Opening, reading and writing files with file control blocks as in DOS 1.
  Searching, deleting and renaming with them works
- Protected mode without DPMI: programs that switch to it themselves, XMS and EMS
- Resident programs
- Coprocessor. Programs that check for one work without it
- Most instructions of the 486 and later. Programs see an 80386

Ctrl-C also ends a program that only computes, unless it reads single keys or
handles Ctrl-C itself.
