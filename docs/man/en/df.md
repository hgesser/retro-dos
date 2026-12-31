<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/df.md)

# NAME

**df** - show the size and free space of drives

# SYNOPSIS

**df**
\[**-h**]
\[**-k**]
\[*drive&nbsp;or&nbsp;file&nbsp;...*]

# DESCRIPTION

**df**
shows for each drive what it is, its size, how much of it is used and how much
is free.
With the name of a file it shows the drive where the file is.

# OPTIONS

**-h**

> Sizes that are easy to read, with K, M, G or T.

**-k**

> Sizes in blocks of 1024 bytes.
> This is the default.

# EXIT STATUS

0

> All drives were shown.

1

> At least one drive or file does not exist.

2

> An option is wrong.

# EXAMPLES

	df -h

	df -h c: d:

# SEE ALSO

[dir](dir.md),
[lsusb](lsusb.md)

Retro-DOS - December 31, 2026
