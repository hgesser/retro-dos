<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/time.md)

# NAME

**time** - show or set the time

# SYNOPSIS

**time**
\[*time*]

# DESCRIPTION

**time**
is a command of COMMAND.COM.
It sets the
*time*
in hours, minutes and seconds, the seconds can be missing.
Without a
*time*
it shows the current one and asks for a new one, and Enter changes nothing.

# EXAMPLES

	time 15:30

	time 15:30:05

# LIMITATIONS

The Raspberry Pi forgets date and time when it is switched off, unless it has a
clock with a battery.
In a network,
[ntpdate](ntpdate.md)
sets both.

# SEE ALSO

[date](date.md),
[ntpdate](ntpdate.md)

Retro-DOS - December 31, 2026
