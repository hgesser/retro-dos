<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/zip.md)

# NAME

**zip** - pack files into a ZIP archive

# SYNOPSIS

**zip**
\[**-rjq**]
\[**-0**&nbsp;...&nbsp;**-9**]
*archive*&nbsp;*file&nbsp;...*  
**zip**
**-d**
\[**-q**]
*archive*&nbsp;*file&nbsp;...*

# DESCRIPTION

**zip**
packs files into the
*archive*.
If it already exists,
**zip**
adds the files and replaces those with the same name.
The names can contain
`*`
and
`?`.
The extension
*.zip*
can be missing.

# OPTIONS

**-r**

> Also pack directories with everything in them.

**-j**

> Store the names without directories.

**-d**

> Delete files from the
> *archive*.

**-q**

> Show nothing except errors.

**-0**

> Do not pack, only store.

**-1** ... **-9**

> From fast to small, 6 if not given.

# EXIT STATUS

0

> Everything worked.

1

> At least one file could not be processed.

2

> The archive cannot be read or written, or an option is wrong.

# EXAMPLES

	zip letters *.txt

	zip -r games.zip games

	zip -d games.zip games\old.bas

# SEE ALSO

[tar](tar.md),
[unzip](unzip.md)

Retro-DOS - December 31, 2026
