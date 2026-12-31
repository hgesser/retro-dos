<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/path.md)

# NAME

**path** - show or set the directories with programs

# SYNOPSIS

**path**
\[*directories*]  
**path**
;

# DESCRIPTION

**path**
is a command of COMMAND.COM.
It tells in which
*directories*
COMMAND.COM looks for programs and batch files that are not in the current
directory.
There is a semicolon between them.
Without
*directories*
it shows the current setting, and with a single semicolon it deletes it.

The setting is in the variable
`PATH`.
To keep it, write the command to
*a:&#92;autoexec.bat*.

# EXAMPLES

	path a:\dos;c:\tools

Add another directory, in a batch file:

	path %PATH%;c:\games

# SEE ALSO

[command](command.md),
[set](set.md)

Retro-DOS - December 31, 2026
