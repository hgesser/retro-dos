<!-- Generated from man/en by "make docs", do not edit -->

[Retro-DOS Manual](README.md) | [Deutsch](../de/edit.md)

# NAME

**edit** - edit text files

# SYNOPSIS

**edit**
\[**/b**]
\[**/i**]
\[**/r**]
\[*file&nbsp;...*]

# DESCRIPTION

**edit**
is the text editor of FreeDOS.
It opens every
*file*
in its own window.
If a
*file*
does not exist,
**edit**
creates it when you save.
The names can contain
`*`
and
`?`.

Alt with a letter opens a menu, for example Alt-F for the files.
The menus also contain search and replace.
**edit**
is always in English.

# OPTIONS

**/b**

> Black and white.

**/i**

> Inverse colors.

**/r**

> Open all files read-only.

**/?**

> Show the options.

# KEYS

F1

> Help.

F10

> Go to the menu.

Ctrl-O, Ctrl-S

> Open or save a file.

Shift with arrow keys

> Mark text.

Ctrl-X, Ctrl-C, Ctrl-V

> Cut, copy or paste.

Ctrl-Z

> Bring back deleted text.

Ctrl-F, F3

> Search, search again.

Alt-F6

> Next window.

Alt-X

> Quit.

# EXAMPLES

	edit a:\autoexec.bat

	edit *.txt

# LIMITATIONS

A file can have at most 300,000 bytes.
Umlauts are stored in the character set 437 of DOS, not in UTF-8.
There is no mouse.

# SEE ALSO

[more](more.md),
[nc](nc.md),
[type](type.md)

Retro-DOS - December 31, 2026
