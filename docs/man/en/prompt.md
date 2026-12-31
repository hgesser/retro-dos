<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/prompt.md)

# NAME

**prompt** - change the text in front of the cursor

# SYNOPSIS

**prompt**
\[*text*]

# DESCRIPTION

**prompt**
is a command of COMMAND.COM.
The
*text*
appears whenever COMMAND.COM waits for a command.
Without a
*text*
it shows the directory and
`>`.

These characters have a special meaning:

`$p`

> Drive and current directory

`$n`

> Current drive

`$d`

> Date

`$t`

> Time

`$v`

> Version of Retro-DOS

`$g`

> The character
> `>`

`$l`

> The character
> `<`

`$b`

> The character |

`$q`

> The character
> `=`

`$_`

> New line

`$h`

> Delete the previous character

`$e`

> Escape, for colors and other ANSI sequences

`$$`

> A dollar sign

The setting is in the variable
`PROMPT`.

# EXAMPLES

	prompt $p$g

	prompt $t$_$p$g

	prompt $e[1;32m$p$g$e[0m

# SEE ALSO

[color](color.md),
[set](set.md)

Retro-DOS - December 31, 2026
