<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/gzip.md)

# NAME

**gzip** - pack or unpack a file in gzip format

# SYNOPSIS

**gzip**
\[**-cdfktv**]
\[**-1**&nbsp;...&nbsp;**-9**]
\[*file&nbsp;...*]

# DESCRIPTION

**gzip**
packs every
*file*
and replaces it with a smaller one that has the extension
*.gz*.
With
**-d**
it unpacks such files again.
The names can contain
`*`
and
`?`.

Without a
*file*
it packs its input and writes the result to the output, so it also works in a
pipe.

**gzip**
is fast, and almost every system can read its files.
[bzip2](bzip2.md)
and
[xz](xz.md)
usually make them smaller.
To pack whole directories, use
[tar](tar.md).

# OPTIONS

**-c**

> Write to the output, do not change any files.

**-d**

> Unpack.

**-f**

> Overwrite existing files without asking.

**-k**

> Keep the original file.

**-t**

> Only test whether the packed file is intact.

**-v**

> Show how much space was saved.

**-1** ... **-9**

> From fast to small, 6 if not given.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be processed.

2

> An option is wrong.

# EXAMPLES

	gzip -v letter.txt

	gzip -d letter.txt.gz

	dir a:\dos | gzip > list.gz

# SEE ALSO

[bzip2](bzip2.md),
[tar](tar.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - December 31, 2026
