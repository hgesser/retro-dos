<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/find.md)

# NAME

**find** - find lines containing a text

# SYNOPSIS

**find**
\[**/v**]
\[**/c**]
\[**/n**]
\[**/i**]
&#34;*text*&#34;
\[*file&nbsp;...*]

# DESCRIPTION

**find**
shows all lines of the files that contain the
*text*.
Without a
*file*
it reads its input, so it also works behind a pipe.
The
*text*
only needs quotation marks if it contains spaces.

# OPTIONS

**/v**

> Show the lines that do not contain the
> *text*.

**/c**

> Only count the lines.

**/n**

> Show the number of each line.

**/i**

> Ignore upper and lower case.

# EXIT STATUS

0

> The
> *text*
> was found.

1

> The
> *text*
> was not found.

2

> An option is wrong or a file cannot be read.

# EXAMPLES

	find /i "error" log.txt

	dir a:\dos | find ".com"

Count the lines without a certain character:

	type list.txt | find /v /c "#"

# LIMITATIONS

The options come first, with spaces between them.
The names of the files must not contain
`*`
or
`?`.

# SEE ALSO

[more](more.md),
[sort](sort.md)

Retro-DOS - December 31, 2026
