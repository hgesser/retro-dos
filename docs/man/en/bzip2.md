<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/bzip2.md)

# NAME

**bzip2** - pack or unpack a file in bzip2 format

# SYNOPSIS

**bzip2**
\[**-cdfktv**]
\[**-1**&nbsp;...&nbsp;**-9**]
\[*file&nbsp;...*]

# DESCRIPTION

**bzip2**
packs every
*file*
and replaces it with a smaller one that has the extension
*.bz2*.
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

**bzip2**
usually packs better than
[gzip](gzip.md),
but is slower.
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

> From fast to small, 9 if not given.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be processed.

2

> An option is wrong.

# EXAMPLES

	bzip2 -v letter.txt

	bzip2 -d letter.txt.bz2

	bzip2 -dc list.txt.bz2 | more

# SEE ALSO

[gzip](gzip.md),
[tar](tar.md),
[xz](xz.md),
[zip](zip.md)

Retro-DOS - December 31, 2026
