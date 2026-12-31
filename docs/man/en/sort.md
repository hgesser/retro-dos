<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/sort.md)

# NAME

**sort** - sort lines of text

# SYNOPSIS

**sort**
\[**/r**]
\[**/+**&zwnj;*n*]
\[*file*]

# DESCRIPTION

**sort**
reads all lines of the
*file*,
sorts them and prints them.
Without a
*file*
it reads its input, so it also works behind a pipe.
The file itself does not change.

Upper and lower case make no difference, and umlauts are next to their base
letters.
Numbers are sorted like text, so
`10`
comes before
`9`.
Equal lines keep their order.

# OPTIONS

**/r**

> Reverse the order.

**/+**&zwnj;*n*

> Compare the lines only from column
> *n*
> on.
> The first column is 1.

# EXIT STATUS

Batch files can check these values with
`if errorlevel`:

0

> Everything was sorted.

2

> The file cannot be opened, the text is too large or an option is wrong.

# EXAMPLES

Sort a list and save the result:

	sort list.txt > sorted.txt

Show a directory sorted by name.
The names begin in column 35:

	dir | sort /+35

# LIMITATIONS

The text may have up to 1 MB and 32,768 lines.

# SEE ALSO

[dir](dir.md),
[find](find.md),
[more](more.md)

Retro-DOS - December 31, 2026
