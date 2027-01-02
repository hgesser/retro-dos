<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/tcc.md)

# NAME

**tcc** - compile C programs

# SYNOPSIS

**tcc**
\[*options*]
*file&nbsp;...*  
**tcc**
**-ar**
\[**rcstvx**]
*library*
\[*file&nbsp;...*]

# DESCRIPTION

**tcc**
makes a program from source code in C.
Without
**-o**
it gets the name of the first
*file*
with the ending
*.com*,
in the current directory.
Several files become one program.
They can also be object files
(*.o*)
and libraries
(*.a*).

Drive A: forgets changes, so work on another one.
[devel](devel.md)
prepares it.

Errors are shown with file and line.
The messages are always English.

# OPTIONS

**-o** *file*

> Name of the result.

**-c**

> Only compile, do not create a program.
> The result is an object file.

**-Wall**

> Show more warnings.

**-D**&zwnj;*name*=*value*

> Define a macro.

**-I**&zwnj;*directory*

> Look for headers there, too.

**-L**&zwnj;*directory*

> Look for libraries there, too.

**-l**&zwnj;*name*

> Use the library
> *libname.a*.
> It belongs after the files that need it.

**-g0**

> Leave out the names and lines for the message after a crash.
> The file gets smaller.

**-E**

> Only show what the preprocessor makes of the file.

**-v**

> Show the version and the files.

**-ar** **rcs** *library* *file ...*

> Create a library from object files.
> **t**
> lists its contents,
> **x**
> unpacks them.

**-h**, **-hh**

> Show all options.

# ENVIRONMENT

`CPATH`

> More directories with headers, separated by semicolons.

`LIBRARY_PATH`

> More directories with libraries.

# FILES

*a:&#92;dos&#92;devel&#92;include*

> Headers of the C library.
> *bdos.h*
> contains the functions of the system,
> *screen.h*,
> *keyboard.h*
> and
> *video.h*
> those for screen, keyboard, graphics and mouse.

*a:&#92;dos&#92;devel&#92;lib*

> The C library.
> It is always used.

*a:&#92;dos&#92;devel&#92;examples*

> Examples:
> *hello.c*,
> *system.c*
> (one source for several systems),
> *calc.c*
> with
> *parser.c*
> (several files),
> *snake.c*
> (colors and keys),
> *keys.c*
> (codes of the keys),
> *list.c*
> (a directory),
> *crash.c*
> (typical errors),
> *web.c*
> (network),
> *twocores.c*
> (second core),
> *fork.c*
> (two processes and a pipe),
> *draw.c*
> (graphics and mouse) and
> *makelib.bat*
> (a library).
> The
> *makefile*
> builds them with
> [make](make.md).

# CRASHES

If a program crashes, Retro-DOS shows the function and the line, and below who called it:

	*** crash.com crashed: reading from address 0x0, a null pointer

	    in boss_of(), crash.c line 15

	    called from main(), crash.c line 36

Functions of the C library have no line, so look at the first one of your own.
A full stack is usually caused by a function that calls itself endlessly.
If a program really needs more than 128 KB of stack, define a global variable:

	unsigned _stklen = 0x100000;

An integer divided by 0 is no crash on this processor, the result is 0.

# EXIT STATUS

0 if everything worked, 1 after an error.

# EXAMPLES

	tcc hello.c

	tcc calc.c parser.c -o mycalc.com

Create a library and use it:

	tcc -c shapes.c

	tcc -ar rcs libshapes.a shapes.o

	tcc useshape.c -L. -lshapes

Code for one system only:

	#ifdef __RETRODOS__

This macro is always defined here,
`__TINYC__`
tells that the compiler is
**tcc**.

# LIMITATIONS

The programs are larger and slower than those from GCC, because
**tcc**
hardly optimizes.
There are no shared libraries, no debugger and no
**-run**.

The standard is C23, but
`constexpr`
and
`#embed`
are missing.

Source code can use UTF-8 or the characters of DOS (CP437).
In the program they become those of CP437.

# SEE ALSO

[devel](devel.md),
[edit](edit.md),
[make](make.md)

Retro-DOS - January 1, 2027
