<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/exit.md)

# NAME

**exit** - leave COMMAND.COM

# SYNOPSIS

**exit**

# DESCRIPTION

**exit**
is a command of COMMAND.COM.
It ends COMMAND.COM and goes back to the program that started it, for example
[nc](nc.md)
or
[gwbasic](gwbasic.md).
In a batch file it ends the batch file together with COMMAND.COM.

The first COMMAND.COM, which Retro-DOS starts itself, cannot be left.
There
**exit**
only ends a batch file, and all variables stay as they are.

# SEE ALSO

[command](command.md)

Retro-DOS - December 31, 2026
