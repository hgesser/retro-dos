<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/call.md)

# NAME

**call** - run a batch file and come back

# SYNOPSIS

**call**
*name*
\[*parameters*]

# DESCRIPTION

**call**
is a command of COMMAND.COM for batch files.
It runs another batch file and then continues with the next line of the current
one.
Without
**call**
the other batch file replaces the current one, and what follows is never
executed.

The
*parameters*
are available as
`%1`
to
`%9`
in the other batch file.
**call**
also works with programs and commands, but there it makes no difference.

# EXAMPLES

	call backup.bat d:\letters

# LIMITATIONS

At most eight batch files can be nested.

# SEE ALSO

[command](command.md),
[goto](goto.md),
[shift](shift.md)

Retro-DOS - December 31, 2026
