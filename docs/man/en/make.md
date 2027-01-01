<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/make.md)

# NAME

**make** - build programs from several files

# SYNOPSIS

**make**
\[**-eiknpqrstS**]
\[**-C**&nbsp;*directory*]
\[**-f**&nbsp;*file*]
\[*macro*=*value*]
\[*target&nbsp;...*]

# DESCRIPTION

**make**
reads in the file
*makefile*
what a program consists of.
It compares the times of the files and only builds again what is older than its sources.
Without a
*target*
it builds the first one in the file.

A rule has the target, a colon and the files it needs.
Below are the commands, each line begins with a tab:

	calc.com: calc.o parser.o

	    tcc calc.o parser.o -o calc.com

How to get from
*name.c*
to
*name.o*
or
*name.com*,
**make**
already knows.
If a command fails,
**make**
stops.

Ctrl-C does this, too, and deletes the target that was not finished.

# OPTIONS

**-C** *directory*

> Change to this directory first.

**-f** *file*

> Read this file instead of
> *makefile*.

**-i**

> Continue after errors.

**-k**

> After an error still build what does not depend on it.

**-n**

> Only show the commands.

**-p**

> Show all macros and rules, also the built-in ones.

**-r**

> Do not use the built-in rules.

**-s**

> Do not show the commands.

**-t**

> Do not build, only set the time of the targets to now.

**-h**

> Show all options.

# MACROS

`$(NAME)`
inserts the value of a macro.
A
*macro*
from the command line replaces the one in the file.

`CC`, `AR`

> The compiler
> `tcc`
> and
> `tcc -ar`
> for libraries.

`CFLAGS`, `LDFLAGS`

> Options for compiling and for creating the program, empty at first.

`LDLIBS`

> Libraries, such as
> `-lshapes`.

`EXE`

> The ending
> *.com*.
> Elsewhere the macro is empty, so
> `calc$(EXE)`
> is right on every system.

`$@`, `$<`, `$^`

> The target, the first and all files it needs.

# COMMANDS

Before a command,
`@`
does not show it and
`-`
ignores its errors.
`a && b`
runs
`b`
only if
`a`
worked.

All programs and the commands of COMMAND.COM are possible.
So that makefiles from Unix work,
**make**
itself knows
`rm`,
`cp`,
`mv`,
`mkdir`,
`cd`,
`echo`
and
`true`.
`cd`
is only valid for its own line.

# EXIT STATUS

0 if everything worked, 2 after an error, 255 after Ctrl-C.

# EXAMPLES

	make

	make calc.com

	make clean

	make -n CFLAGS=-Wall

The
*makefile*
of the examples shows programs from one and from several files and a library:

	edit a:\dos\devel\examples\makefile

# LIMITATIONS

The times of files have a resolution of two seconds.
A change that soon after building is not noticed.

Set the clock with
`date`
if there is no network.
**make**
tells if a file is from the future.

COMMAND.COM can only run lines with up to 250 characters.
For programs without
`<`,
`>`
and
|
there is no such limit.

Functions of GNU make such as
`$(wildcard)`
and rules with
`%`
are missing, and
**-j**
has no effect.
**make**
can call itself, but only eight programs can be active at once.

# SEE ALSO

[devel](devel.md),
[tcc](tcc.md),
[touch](touch.md)

Retro-DOS - January 1, 2027
