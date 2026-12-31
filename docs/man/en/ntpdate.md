<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/ntpdate.md)

# NAME

**ntpdate** - set the clock from the network

# SYNOPSIS

**ntpdate**
\[**-q**]
\[**-w**&nbsp;*seconds*]
\[*server&nbsp;...*]

# DESCRIPTION

**ntpdate**
asks a time server on the internet and sets date and time.
If one
*server*
does not answer, it tries the next.
Without a
*server*
it takes those from
*ntp.conf*.

Time servers do not know where you are, so
**ntpdate**
needs your time zone.
It is in the variable
`TZ`
or in the file
*TZ*,
written as in Unix:
`CET-1CEST,M3.5.0,M10.5.0/3`
is the time in Germany with summer time,
`UTC0`
is the world time.

*a:&#92;autoexec.bat*
calls
**ntpdate**
at startup.

# OPTIONS

**-q**

> Only show the time, do not set the clock.

**-w** *seconds*

> Wait up to so many
> *seconds*
> for the network.

# FILES

*a:&#92;dos&#92;etc&#92;ntp.conf*

> The time servers.

*a:&#92;dos&#92;etc&#92;TZ*

> The time zone.

# EXIT STATUS

0

> The clock is set, or with
> **-q**
> the time was shown.

1

> There was no answer, or there is no network.

2

> An option is wrong.

# EXAMPLES

	ntpdate

	ntpdate -q pool.ntp.org

# SEE ALSO

[date](date.md),
[host](host.md),
[time](time.md)

Retro-DOS - December 31, 2026
