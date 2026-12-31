<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/man.md)

# NAME

**man** - show the manual page of a program

# SYNOPSIS

**man**
\[*name*]

# DESCRIPTION

**man**
shows the page about the program or command
*name*.
Without a
*name*
it lists all pages.

The variable
`LANG`
selects the language, for example
`set LANG=de`
for German.
If a page does not exist in this language, the English one appears.

If the output goes to a file or into a pipe,
**man**
writes plain text without colors.

# KEYS

Up, Down

> One line back or forward.
> Enter works like Down.

Space, Page down

> Next page.

b, Page up

> Previous page.

Home, End

> Beginning or end of the text.

/

> Search for a text, upper and lower case make no difference.

n, N

> Next or previous place with this text.

q, Esc

> Quit.

# FILES

*a:&#92;dos&#92;man&#92;en*, *a:&#92;dos&#92;man&#92;de*

> The finished pages in English and German.

# EXAMPLES

	man dir

	man wget > wget.txt

# SEE ALSO

[less](less.md),
[more](more.md)

Retro-DOS - December 31, 2026
