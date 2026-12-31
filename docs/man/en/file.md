<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/file.md)

# NAME

**file** - tell from the content what a file contains

# SYNOPSIS

**file**
\[**-b**]
\[**-i**]
\[**-k**]
*file&nbsp;...*

# DESCRIPTION

**file**
looks at the beginning of every
*file*
and tells what it is, for example a text, an image or an archive.
The extension of the name does not matter.
The names can contain
`*`
and
`?`.

**file**
knows a lot of formats.
This is the program of the same name from Unix, and its messages are always in
English.

# OPTIONS

**-b**

> Do not show the names of the files.

**-i**

> Show the type as on the internet, for example
> `text/plain`.

**-k**

> Do not stop at the first match.

**--help**

> Show all options.

# FILES

*a:&#92;dos&#92;magic.mgc*

> The rules for recognizing the formats.
> The variable
> `MAGIC`
> can name another file.

# EXAMPLES

	file photo.jpg

	file c:\downloads\*

# SEE ALSO

[dir](dir.md),
[type](type.md)

Retro-DOS - December 31, 2026
