<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/move.md)

# NAME

**move** - move files and directories

# SYNOPSIS

**move**
*source*&nbsp;*target*

# DESCRIPTION

**move**
is a command of COMMAND.COM.
It moves the file or directory
*source*.
If
*target*
is a directory, it keeps its name there.
Otherwise
*target*
is the new name.

The
*source*
can contain
`*`
and
`?`,
then
**move**
moves the matching files but no directories, and the
*target*
must be a directory.
If a file already exists,
**move**
asks: Yes, No or All.

# EXAMPLES

	move *.txt c:\texts

	move c:\old c:\archive\old

# LIMITATIONS

Directories can only be moved within a drive.

# SEE ALSO

[copy](copy.md),
[ren](ren.md)

Retro-DOS - December 31, 2026
