<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/shift.md)

# NAME

**shift** - move on the parameters of a batch file

# SYNOPSIS

**shift**

# DESCRIPTION

**shift**
is a command of COMMAND.COM for batch files.
After it,
`%1`
contains what was in
`%2`
before,
`%2`
contains
`%3`
and so on.
So a batch file can use more than nine parameters or work on all of them one
after the other.
`%0`
moves, too, and then contains the first parameter.

# EXAMPLES

	:next

	if "%1"=="" goto done

	type %1

	shift

	goto next

	:done

# SEE ALSO

[call](call.md),
[goto](goto.md)

Retro-DOS - December 31, 2026
