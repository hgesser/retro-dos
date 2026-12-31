<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/touch.md)

# NAME

**touch** - set the time of files or create empty ones

# SYNOPSIS

**touch**
\[**-c**]
*file&nbsp;...*

# DESCRIPTION

**touch**
sets the date and time of every
*file*
to now.
If a
*file*
does not exist, it creates an empty one.
The names can contain
`*`
and
`?`,
then
**touch**
only changes existing files.

# OPTIONS

**-c**

> Do not create missing files.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be changed, or no file was given.

# EXAMPLES

	touch new.txt

	touch -c *.txt

# SEE ALSO

[copy](copy.md),
[date](date.md),
[dir](dir.md)

Retro-DOS - December 31, 2026
