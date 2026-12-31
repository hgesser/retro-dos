<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/set.md)

# NAME

**set** - show or change variables

# SYNOPSIS

**set**
\[*name*=\[*value*]]

# DESCRIPTION

**set**
is a command of COMMAND.COM.
It gives the variable
*name*
a
*value*.
Without a
*value*
after the equals sign it deletes the variable.
**set**
alone shows all variables.

Programs get a copy of all variables.
Batch files use the value with
`%NAME%`.
The names are always in upper case, and spaces after the equals sign belong to
the value.

These have a meaning in Retro-DOS:

`LANG`

> Language of the messages:
> `de`
> for German, otherwise English.

`PATH`

> Directories with programs, see
> [path](path.md).

`PROMPT`

> Text in front of the cursor, see
> [prompt](prompt.md).

`TEMP`

> Directory for temporary files.

`COMSPEC`

> Path of COMMAND.COM.

`TZ`

> Time zone, see
> [ntpdate](ntpdate.md).

`DOSVER`

> Version of MS-DOS that
> [x86](x86.md)
> reports to programs.

To set a variable at every start, write the command to
*a:&#92;autoexec.bat*.

# EXAMPLES

	set LANG=de

	set TEMP=c:\temp

# SEE ALSO

[command](command.md),
[path](path.md),
[prompt](prompt.md)

Retro-DOS - December 31, 2026
