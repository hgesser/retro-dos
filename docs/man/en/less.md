<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/less.md)

# NAME

**less** - show a text file, with search

# SYNOPSIS

**less**
\[*file*]

# DESCRIPTION

**less**
shows the text
*file*
on the whole screen.
Unlike
[more](more.md)
it can also go back and search.
Without a
*file*
it reads its input, so it also works behind a pipe.
The keys are the same as in
[man](man.md).

If the output goes to a file or into a pipe,
**less**
only passes on the text.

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

# EXIT STATUS

0

> The text was shown.

1

> The
> *file*
> cannot be read, or it is too long for the memory.

2

> The number of parameters is wrong, or there is no input.

# EXAMPLES

	less a:\autoexec.bat

	dir a:\dos | less

# LIMITATIONS

Lines with more than 80 characters continue in the next line of the screen.
**less**
first reads the whole text, so a very long one takes a moment.
Umlauts and other special characters only look right in the character set 437
of DOS, not in UTF-8.

# SEE ALSO

[edit](edit.md),
[find](find.md),
[man](man.md),
[more](more.md),
[type](type.md)

Retro-DOS - December 31, 2026
