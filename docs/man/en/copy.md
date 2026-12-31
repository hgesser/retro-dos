<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/copy.md)

# NAME

**copy** - copy files

# SYNOPSIS

**copy**
*source*
\[*target*]

# DESCRIPTION

**copy**
is a command of COMMAND.COM.
It copies the file
*source*
to
*target*.
If
*target*
is a directory, the copy gets the same name there.
Without a
*target*
the copy goes to the current directory.

The
*source*
can contain
`*`
and
`?`.
A directory as
*source*
means all files in it.
For several files the
*target*
must be a directory.

If a file already exists,
**copy**
asks: Yes, No or All.
The copy keeps the date and time of the original.

As
*source*,
`con`
is the keyboard: what you type goes to the file until you enter Ctrl-Z. As
*target*,
`con`
is the screen.

# EXAMPLES

	copy letter.txt c:\backup

	copy a:\dos\*.com c:\tools

	copy con note.txt

# LIMITATIONS

**copy**
does not copy subdirectories, and it skips hidden files.
For whole directories, pack them with
[tar](tar.md)
or use
[nc](nc.md).

# SEE ALSO

[del](del.md),
[move](move.md),
[ren](ren.md)

Retro-DOS - December 31, 2026
