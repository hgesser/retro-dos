# x86: programs for MS-DOS

`x86 program [parameters]` runs a `.com` or `.exe` file for MS-DOS. COMMAND.COM
does this on its own as soon as the kernel reports that a program was not made for
Retro-DOS. The header of the file decides about `.com` or `.exe`, not the name.

| File | Task |
|---|---|
| `cpu.c` | the processor: an 80386 in real mode |
| `main.c` | loads the program, relocates `.exe` files, creates the PSP |
| `memory.c` | the 640 KB with control blocks as in MS-DOS |
| `dos.c` | `int 21h`, translates calls for the BDOS |
| `files.c` | handles, short names, searching for files |
| `video.c` | the text screen: `int 10h` and the memory at `B800h` |
| `bios.c` | the other interrupts, clock, keyboard |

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

Files with long names appear with their short ones, such as `LONGNA~1.TXT`.

We claim to be MS-DOS 6.22. Some programs, such as the COMMAND.COM of MS-DOS, only
run with their own version. `set DOSVER=5.0` changes the one we report.

Many tools of FreeDOS work, such as XCOPY, MOVE, FC, FIND and SORT, also 4DOS. Some
files from the drive Z: of DOSBox have only 21 bytes, such as TREE.COM. They call
code inside DOSBox, so they cannot run here.

The COMMAND.COM of MS-DOS 6.22 works. If it starts itself or another program, that
runs in an emulator of its own. `COMSPEC` then points to this COMMAND.COM.

## What is missing

- Graphics, `x86` points this out. Text modes with other sizes than 80 x 25
- Mouse, sound, printer and serial port. The latter two swallow everything
- Opening, reading and writing files with file control blocks as in DOS 1.
  Searching, deleting and renaming with them works
- Protected mode and extended memory. Programs with a DOS extender need both and
  end with a message of their own or of `x86`
- Resident programs
- Coprocessor. Programs that check for one work without it
- Instructions of the 486 and later. Programs see an 80386

Ctrl-C also ends a program that only computes, unless it reads single keys or
handles Ctrl-C itself.
