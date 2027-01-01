<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/gwbasic.md)

# NAME

**gwbasic** - write and run programs in BASIC

# SYNOPSIS

**gwbasic**
\[**-f**]
\[**--lpt**&nbsp;*file*]
\[*program*]

# DESCRIPTION

**gwbasic**
is an interpreter for GW-BASIC, the BASIC of old PCs.
With a
*program*
it runs this file, and the extension
*.bas*
can be missing.
Without one it waits for your input.

Lines with a number in front become part of the program, others are executed at
once.
The most important commands:

`LIST`

> Show the program.

`RUN`

> Start the program.

`NEW`

> Delete the program in memory.

`LOAD "name"`

> Load a program.

`SAVE "name"`

> Save the program.

`FILES`

> Show the files of the directory.

`SYSTEM`

> Quit.

`SCREEN 1`
is graphics with 320 x 200 pixels in 4 colors,
`SCREEN 2`
with 640 x 200 in 2 colors.
**gwbasic**
is always in English.

If the output goes to a file or a pipe, there is no BASIC screen.
**gwbasic**
then only writes the text, without colors, and quits at the end of the program.

# OPTIONS

**-f**

> Use the whole screen instead of 25 lines.

**--lpt** *file*

> File for the output of
> `LPRINT`,
> normally
> *LPT1.TXT*.

**-h**

> Show the options.

# KEYS

F1 to F10

> Often used commands, F2 is
> `RUN`.

Enter

> Take the whole line under the cursor, so you can also change lines that are
> already on the screen.

Ctrl-C

> Stop the program, but stay in BASIC.

# FILES

*a:&#92;dos&#92;\*.bas*

> Examples: graphics, curves and a guessing game.

# EXAMPLES

	gwbasic a:\dos\grafik

	gwbasic list > list.txt

A small program:

	10 FOR I = 1 TO 10

	20 PRINT I, I * I

	30 NEXT

	RUN

# LIMITATIONS

There is no sound, and
`PAINT`
knows no patterns.

# SEE ALSO

[edit](edit.md),
[paint](paint.md)

Retro-DOS - December 31, 2026
