<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/unzip.md)

# NAME

**unzip** - extract files from a ZIP archive

# SYNOPSIS

**unzip**
\[**-ltponjq**]
*archive*
\[*file&nbsp;...*]
\[**-d**&nbsp;*directory*]

# DESCRIPTION

**unzip**
extracts all files of the
*archive*,
or only the given ones, with their directories.
The names can contain
`*`
and
`?`.
The extension
*.zip*
can be missing.

If a file already exists,
**unzip**
asks.

# OPTIONS

**-l**

> Only list the content.

**-t**

> Only test whether the archive is intact.

**-p**

> Write the files to the output, for example into a pipe.

**-d** *directory*

> Extract to this
> *directory*.

**-o**

> Always overwrite existing files.

**-n**

> Never overwrite existing files.

**-j**

> Extract without directories.

**-q**

> Show nothing except errors.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be extracted or was not found.

2

> The archive cannot be read, or an option is wrong.

# EXAMPLES

	unzip -l games.zip

	unzip games.zip -d c:\games

	unzip -p games.zip readme.txt | more

# LIMITATIONS

**unzip**
skips encrypted files.

# SEE ALSO

[tar](tar.md),
[zip](zip.md)

Retro-DOS - December 31, 2026
