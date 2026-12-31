<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/dir.md)

# NAME

**dir** - list the files in a directory

# SYNOPSIS

**dir**
\[**/w**]
\[**/x**]
\[*path*]

# DESCRIPTION

**dir**
is a command of COMMAND.COM.
It shows date, time, size and name of all files in a directory, and at the end
their number and the free space of the drive.
Directories have
`<DIR>`
instead of a size.

The
*path*
can be a drive, a directory or a file name.
Without it,
**dir**
shows the current directory.
In a file name,
`*`
stands for any number of characters and
`?`
for a single one.
A name without a dot also finds files with an extension:
`dir hello`
shows
*hello.com*
and
*hello.txt*.
Put names with spaces in quotation marks.

The files come in the order in which they are stored, not sorted.
Hidden files are not shown.
On the screen, directories, programs and batch files have their own colors.

# OPTIONS

**/w**

> Show only the names, in several columns.
> Directories are in brackets.

**/x**

> Also show the short name of each file, like
> *LONGNA~1.TXT*.
> MS-DOS programs only see these names.

# EXAMPLES

Show all text files on drive C:

	dir c:\*.txt

Show the programs of Retro-DOS page by page:

	dir a:\dos | more

Save the list of a directory to a file:

	dir "c:\my files" > list.txt

# SEE ALSO

[more](more.md),
[sort](sort.md)

Retro-DOS - December 31, 2026
