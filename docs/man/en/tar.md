<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/tar.md)

# NAME

**tar** - pack files into an archive and extract them

# SYNOPSIS

**tar**
**c**|**x**|**t**\[**vkzjJ**]**f**&nbsp;*archive*
\[**-C**&nbsp;*directory*]
\[*file&nbsp;...*]

# DESCRIPTION

**tar**
puts files and whole directories into one
*archive*,
and gets them out again.
The first letter says what to do.
A
*file*
can contain
`*`
and
`?`.

When creating an archive, its extension decides how it is packed:
*.tar*
not at all,
*.tgz*
or
*.tar.gz*
with gzip,
*.tar.bz2*
with bzip2 and
*.tar.xz*
with xz.
When reading,
**tar**
recognizes this by itself.

With
`-`
as
*archive*,
**tar**
writes to the output or reads its input.

# OPTIONS

**c**

> Create an
> *archive*.

**x**

> Extract all files, or only the given ones.

**t**

> List the content.

**f** *archive*

> Name of the
> *archive*.

**v**

> Name the files while working.

**k**

> Keep existing files.
> Without it they are overwritten.

**z**

> Pack with gzip.

**j**

> Pack with bzip2.

**J**

> Pack with xz.

**-1** ... **-9**

> From fast to small.

**-C** *directory*

> Take the files from this
> *directory*,
> or extract them there.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be processed.

2

> The archive cannot be read or written, or an option is wrong.

# EXAMPLES

	tar czf letters.tgz letters

	tar tf letters.tgz

	tar xf letters.tgz -C d:\copy

# SEE ALSO

[bzip2](bzip2.md),
[gzip](gzip.md),
[unzip](unzip.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - December 31, 2026
