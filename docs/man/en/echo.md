<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/echo.md)

# NAME

**echo** - show a text, or switch the display of commands

# SYNOPSIS

**echo**
\[*text*]  
**echo**
**on**  
**echo**
**off**

# DESCRIPTION

**echo**
is a command of COMMAND.COM.
It shows the
*text*.
Without a
*text*
it tells whether commands are shown.

Batch files show every command before they run it.
After
**echo**
**off**
they do not.
When the batch file ends, the old state comes back.
A single command is not shown if
`@`
is in front of it.

**echo**
with a dot directly after it shows an empty line.

# EXAMPLES

The usual start of a batch file:

	@echo off

	echo Hello %1

	echo.

Write a line to a file and append another one:

	echo first line > note.txt

	echo second line >> note.txt

# SEE ALSO

[command](command.md),
[pause](pause.md),
[rem](rem.md)

Retro-DOS - December 31, 2026
