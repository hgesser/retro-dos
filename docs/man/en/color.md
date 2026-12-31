<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/color.md)

# NAME

**color** - set the colors of the text

# SYNOPSIS

**color**
\[*colors*]

# DESCRIPTION

**color**
is a command of COMMAND.COM.
The
*colors*
are two digits: the first one is the background, the second one the text.
Both must be different.
Without
*colors*
the default colors come back.

`0`

> Black

`1`

> Blue

`2`

> Green

`3`

> Cyan

`4`

> Red

`5`

> Magenta

`6`

> Brown

`7`

> Light gray

`8`

> Gray

`9`

> Light blue

`a`

> Light green

`b`

> Light cyan

`c`

> Light red

`d`

> Pink

`e`

> Yellow

`f`

> White

# EXAMPLES

White text on blue, clear the screen in these colors:

	color 1f

	cls

# SEE ALSO

[cls](cls.md),
[prompt](prompt.md)

Retro-DOS - December 31, 2026
