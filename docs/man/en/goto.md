<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/goto.md)

# NAME

**goto** - continue at another place in a batch file

# SYNOPSIS

**goto**
*label*

# DESCRIPTION

**goto**
is a command of COMMAND.COM for batch files.
The batch file continues after the line that contains a colon and the
*label*.
Upper and lower case make no difference.
If there is no such line, the batch file ends.

# EXAMPLES

Show all parameters:

	:next

	if "%1"=="" goto done

	echo %1

	shift

	goto next

	:done

# SEE ALSO

[call](call.md),
[if](if.md),
[shift](shift.md)

Retro-DOS - December 31, 2026
