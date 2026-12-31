<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ren.md)

# NAME

**ren**,
**rename** - rename files and directories

# SYNOPSIS

**ren**
*old*&nbsp;*new*

# DESCRIPTION

**ren**
is a command of COMMAND.COM.
It gives a file or directory a new name in the same directory.
The
*new*
name must not contain a path.

With
`*`
and
`?`
you can rename several files at once.
In the
*new*
name
`*`
stands for the rest of the old name and
`?`
for a single character of it.
The parts before and after the last dot are treated separately.
Directories are only renamed without these characters.

# EXAMPLES

	ren letter.txt old.txt

	ren c:\texts\*.txt *.bak

# SEE ALSO

[move](move.md)

Retro-DOS - December 31, 2026
