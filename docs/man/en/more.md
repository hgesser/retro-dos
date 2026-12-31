<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/more.md)

# NAME

**more** - show text page by page

# SYNOPSIS

**more**
\[*file*]

# DESCRIPTION

**more**
shows the text
*file*
and waits after each page.
Without a
*file*
it reads its input, so it also works behind a pipe.

# KEYS

Enter

> Next line.

q, Esc

> Quit.

Any other key

> Next page.

# EXAMPLES

	more a:\autoexec.bat

	dir a:\dos | more

# LIMITATIONS

**more**
cannot go back or search, for this there is
[less](less.md).

# SEE ALSO

[find](find.md),
[less](less.md),
[type](type.md)

Retro-DOS - December 31, 2026
