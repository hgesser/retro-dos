<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/xz.md)

# NAME

**xz** - pack or unpack a file in xz format

# SYNOPSIS

**xz**
\[**-cdfktv**]
\[**-1**&nbsp;...&nbsp;**-9**]
\[*file&nbsp;...*]

# DESCRIPTION

**xz**
packs every
*file*
and replaces it with a smaller one that has the extension
*.xz*.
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

**xz**
usually makes the smallest files, but needs more time and memory than
[gzip](gzip.md)
and
[bzip2](bzip2.md).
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

	xz -v letter.txt

	xz -d letter.txt.xz

	xz -dc list.txt.xz | more

# SEE ALSO

[bzip2](bzip2.md),
[gzip](gzip.md),
[tar](tar.md),
[zip](zip.md)

Retro-DOS - December 31, 2026
