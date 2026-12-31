<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/date.md)

# NAME

**date** - show or set the date

# SYNOPSIS

**date**
\[*date*]

# DESCRIPTION

**date**
is a command of COMMAND.COM.
It sets the date.
Without a
*date*
it shows the current one and asks for a new one, and Enter changes nothing.

You can always type
`2026-12-31`
or
`31.12.2026`.
With other separators the order depends on the language, see
`LANG`
in
[set](set.md).

# EXAMPLES

	date 2026-12-31

# LIMITATIONS

The Raspberry Pi forgets date and time when it is switched off, unless it has a
clock with a battery.
In a network,
[ntpdate](ntpdate.md)
sets both.

# SEE ALSO

[ntpdate](ntpdate.md),
[time](time.md)

Retro-DOS - December 31, 2026
