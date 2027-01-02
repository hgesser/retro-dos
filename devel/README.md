# Developing programs

Everything here is for writing programs in C that run on Retro-DOS, on the Pi itself or on
the Mac. On the Pi it is in `a:\dos\devel`, the program is in [`libs/tinycc`](../libs/README.md#tinycc).

| What | Purpose |
|---|---|
| `devel.bat` | prepares a drive: directories, `HOME`, `CPATH`, `LIBRARY_PATH` and `PATH`, see `man devel` |
| `examples` | small programs, a library and a `makefile` for all of them |
| `tinycc` | `makefile` with which TCC compiles itself |
| `disk` | generated, becomes `\dos\devel`: `tcc.com`, `make.com`, headers, libraries, examples |
| `unix` | `screen.h` and `keyboard.h` for macOS and Linux |
| `mac/tcc` | generated: the same compiler for the Mac, creates programs for Retro-DOS |
| `mac/cc` | generated: creates programs for the Mac, with the headers from `unix` |

## On the Pi

    devel d:
    cd d:\local\src
    copy a:\dos\devel\examples\*.*
    tcc hello.c
    hello
    make

## On the Mac

    devel/mac/tcc hello.c           creates hello.com for Retro-DOS
    devel/mac/cc hello.c -o hello   creates a program for the Mac

`devel/mac/tcc` uses the same headers and libraries as `tcc` on the Pi, so a source that
compiles with one compiles with the other. The programs are the same, too, except for the last
digits of constants of the type `long double` on a Mac with an Intel processor.

Programs in `tools/` are still compiled by GCC, they are smaller and faster.

## make

`make` is [pdpmake](../tools/make/README.md). `examples/makefile` also works with the `make` of
the Mac. This is what makes that possible:

- Programs are called `prog$(EXE)`. `EXE` is `.com` on Retro-DOS and empty elsewhere.
- `CC` and `AR` are `tcc` and `tcc -ar` here. Makefiles use the macros instead of names.
- `rm`, `cp`, `mv` and `mkdir -p` work on Retro-DOS, too, but only inside a makefile.
- Write paths with `/`.

Functions of GNU make such as `$(wildcard ...)`, `$(shell ...)` and rules with `%` are missing.
Instead of these there are `name != command` and rules such as `.c.o:`.

For programs with `screen.h` the Mac needs the right compiler, in a copy of `examples`:

    make CC=~/retro-dos/devel/mac/cc

## The compiler compiles itself

    make tcc-source         on the Mac, creates devel/tinycc/source

Copy this directory to a drive of the Pi, for example to `d:\local\src\tcc`. There:

    make                    creates new\tcc.com and new\lib\libtcc1.a
    make again              the new compiler compiles itself, again\tcc.com is the same file

On the Mac the result is the same, too: `make CC=.../devel/mac/tcc AR=".../devel/mac/tcc -ar"`.

## One source for several systems

What uses only standard C compiles everywhere without changes. For the rest there are macros
that the compilers define:

| Macro | Meaning |
|---|---|
| `__RETRODOS__` | the program is for Retro-DOS, with GCC as well as with TCC |
| `__APPLE__`, `__linux__` | the program is for macOS or Linux |
| `__TINYC__` | the compiler is TCC |
| `__GNUC__` | the compiler is GCC or pretends to be |

The developer manual in [`manuals`](../manuals/README.md) explains all of this in detail.
`examples/system.c` shows how to use the macros. All functions of the system itself are in the
[table of BDOS functions](../docs/bdos/README.md).

`devel/mac/cc` calls the compiler of the Mac and adds what Retro-DOS has beyond the C
standard, so that more sources work without changes:

| Header | On the Mac |
|---|---|
| `screen.h`, `keyboard.h` | work in the terminal. It gets 80 x 30 characters, if it can change its size. `screen_read()` only returns spaces |
| `string.h`, `stdlib.h`, `io.h` | also `stricmp()`, `strupr()`, `itoa()` and the like |
| `bdos.h`, `video.h`, `dir.h`, `netname.h` | missing, use `#ifdef __RETRODOS__` |

Text in the program is CP437 on Retro-DOS and UTF-8 on the Mac. `printf()` and
`screen_text()` do the right thing in both cases. Only who puts single characters into the
array `screen` has to use CP437 everywhere, such as `0xC4` for a line.

Other differences: `long double` is less accurate on Macs with an Intel processor, `char` has
no sign on Retro-DOS, and `clock()` counts the time that has passed.

## Examples

| File | What it shows | Mac |
|---|---|:-:|
| `hello.c` | the first program | X |
| `system.c` | one source for several systems, and a call of the BDOS | X |
| `calc.c`, `parser.c` | a program from several files: `tcc calc.c parser.c` | X |
| `snake.c` | a game with colors and keys | X |
| `keys.c` | all colors, and the codes of the keys | X |
| `list.c` | reading a directory | X |
| `crash.c` | typical errors, see below | X |
| `draw.c` | graphics and mouse | – |
| `web.c` | fetching a page over the network | – |
| `twocores.c` | calculating on the second core | – |
| `fork.c` | `fork()` and a pipe, as in Unix | X |
| `shapes.c`, `useshape.c`, `makelib.bat` | a library | – |

## Crashes

If a program makes an error that the processor notices, the kernel ends it and tells where that
was and who called the function:

    *** crash.com crashed: reading from address 0x0, a null pointer
        in boss_of(), crash.c line 15
        called from main(), crash.c line 36

- TCC puts the names and lines behind the program in the file. They do not need memory while it
  runs. `tcc -g0` leaves them out.
- Functions of the C library have a name, but no line.
- `abort()` and a failed `assert()` also show who called them.
- Below the stack is a small area without access. So endless recursion is noticed, before it
  destroys other data. A program that needs more than 128 KB of stack defines a global variable
  `unsigned _stklen = 0x100000;`.
- Programs in `tools/` are compiled by GCC and have no names. There the addresses are those of
  the `.elf` file: `aarch64-elf-addr2line -f -e tools/less/less.elf 0x200118`.
- Not every error is noticed: a wrong pointer into memory that exists changes something there.
  And an integer divided by 0 is 0 on this processor.

`kernel/program.h` describes the format, `libs/tinycc/tccretro.c` writes it and `kernel/crash.c`
reads it.

## Libraries

Only static ones: a library becomes part of the program. `examples/makelib.bat` shows all
steps, and `examples/makefile` does the same with `make`.
