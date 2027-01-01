# Developing programs

Everything here is for writing programs in C that run on Retro-DOS, on the Pi itself or on
the Mac. On the Pi it is in `a:\dos\devel`, the program is in [`libs/tinycc`](../libs/README.md#tinycc).

| What | Purpose |
|---|---|
| `devel.bat` | prepares a drive: directories, `HOME`, `CPATH`, `LIBRARY_PATH` and `PATH`, see `man devel` |
| `examples` | small programs and a library |
| `disk` | generated, becomes `\dos\devel`: `tcc.com`, headers, libraries, examples |
| `mac/tcc` | generated: the same compiler for the Mac, creates programs for Retro-DOS |

## On the Pi

    devel d:
    cd d:\local\src
    copy a:\dos\devel\examples\*.*
    tcc hello.c
    hello

## On the Mac

    devel/mac/tcc hello.c           creates hello.com for Retro-DOS
    cc hello.c -o hello             creates a program for the Mac

`devel/mac/tcc` uses the same headers and libraries as `tcc` on the Pi, so a source that
compiles with one compiles with the other. The programs are the same, too, except for the last
digits of constants of the type `long double` on a Mac with an Intel processor.

Programs in `tools/` are still compiled by GCC, they are smaller and faster.

## One source for several systems

What uses only standard C compiles everywhere without changes. For the rest there are macros
that the compilers define:

| Macro | Meaning |
|---|---|
| `__RETRODOS__` | the program is for Retro-DOS, with GCC as well as with TCC |
| `__APPLE__`, `__linux__` | the program is for macOS or Linux |
| `__TINYC__` | the compiler is TCC |
| `__GNUC__` | the compiler is GCC or pretends to be |

`examples/system.c` shows how to use them. `bdos.h`, `screen.h`, `keyboard.h` and `video.h`
only exist for Retro-DOS.

## Libraries

Only static ones: a library becomes part of the program. `examples/makelib.bat` shows all
steps.
